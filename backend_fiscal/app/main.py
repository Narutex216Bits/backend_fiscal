# app/main.py
from fastapi import FastAPI, HTTPException, Depends
from fastapi.middleware.cors import CORSMiddleware
from sqlalchemy.orm import Session
from datetime import datetime, timedelta
import jwt
import os
import json
from dotenv import load_dotenv
from pydantic import BaseModel
from typing import Optional, List

# Importa nossos módulos
from app.database import get_db, Venda, ItemVenda, Produto, engine
from app.models import VendaRequest, LicencaRequest, ProdutoItem

load_dotenv()

app = FastAPI(
    title="Backend Fiscal PDV - PoC com PyNFe",
    description="Emite NFC-e (homologação) com Python",
    version="1.0.0"
)

# CORS para o PDV em C (qualquer IP na PoC)
app.add_middleware(
    CORSMiddleware,
    allow_origins=["*"],
    allow_credentials=True,
    allow_methods=["*"],
    allow_headers=["*"],
)

# Chave secreta para JWT (em produção, use variável de ambiente)
JWT_SECRET = os.getenv("JWT_SECRET", "super_secret_change_me")
CERT_PATH = os.getenv("CERTIFICADO_PATH", None)  # Ex: "certificado.pfx"
CERT_PASS = os.getenv("CERTIFICADO_SENHA", "")

# ====================
# MODELOS PYDANTIC (adicionais)
# ====================

class ProdutoCreate(BaseModel):
    codigo: str
    descricao: str
    preco: float
    estoque: float = 0

class ProdutoUpdate(BaseModel):
    descricao: Optional[str] = None
    preco: Optional[float] = None
    estoque: Optional[float] = None

# ====================
# ENDPOINTS DE PRODUTOS
# ====================

@app.get("/produtos")
async def listar_produtos(db: Session = Depends(get_db)):
    """Lista todos os produtos cadastrados"""
    produtos = db.query(Produto).all()
    return produtos

@app.post("/produtos")
async def criar_produto(produto: ProdutoCreate, db: Session = Depends(get_db)):
    """Cadastra um novo produto"""
    # Verifica se já existe produto com esse código
    existente = db.query(Produto).filter(Produto.codigo == produto.codigo).first()
    if existente:
        raise HTTPException(status_code=400, detail="Já existe um produto com este código")
    
    novo = Produto(
        codigo=produto.codigo,
        descricao=produto.descricao,
        preco=produto.preco,
        estoque=produto.estoque
    )
    db.add(novo)
    db.commit()
    db.refresh(novo)
    return novo

@app.get("/produtos/{codigo}")
async def buscar_produto(codigo: str, db: Session = Depends(get_db)):
    """Busca um produto pelo código (ex: '001')"""
    produto = db.query(Produto).filter(Produto.codigo == codigo).first()
    if not produto:
        raise HTTPException(status_code=404, detail="Produto não encontrado")
    return produto

@app.put("/produtos/{codigo}")
async def atualizar_produto(codigo: str, dados: ProdutoUpdate, db: Session = Depends(get_db)):
    """Atualiza descrição, preço ou estoque de um produto"""
    produto = db.query(Produto).filter(Produto.codigo == codigo).first()
    if not produto:
        raise HTTPException(status_code=404, detail="Produto não encontrado")
    
    if dados.descricao is not None:
        produto.descricao = dados.descricao
    if dados.preco is not None:
        produto.preco = dados.preco
    if dados.estoque is not None:
        produto.estoque = dados.estoque
    
    db.commit()
    db.refresh(produto)
    return produto

@app.get("/estoque/{codigo}")
async def consultar_estoque(codigo: str, db: Session = Depends(get_db)):
    """Retorna o estoque atual de um produto"""
    produto = db.query(Produto).filter(Produto.codigo == codigo).first()
    if not produto:
        raise HTTPException(status_code=404, detail="Produto não encontrado")
    return {"codigo": produto.codigo, "descricao": produto.descricao, "estoque": produto.estoque}

# ====================
# ROTA DE SAÚDE
# ====================

@app.get("/health")
async def health_check():
    return {"status": "online", "timestamp": datetime.now().isoformat()}

# ====================
# VALIDAÇÃO DE LICENÇA (simulada)
# ====================

@app.post("/validar_licenca")
async def validar_licenca(dados: LicencaRequest):
    if dados.chave_licenca == "SAAS-ABCD-1234":
        token = jwt.encode(
            {"pdv_id": "PDV-001", "exp": datetime.utcnow() + timedelta(hours=24)},
            JWT_SECRET,
            algorithm="HS256"
        )
        return {"status": "valid", "store_name": "PoC Store", "access_token": token}
    raise HTTPException(status_code=403, detail="Licença inválida")

# ====================
# EMISSÃO DE NOTA FISCAL
# ====================

@app.post("/emitir_nota")
async def emitir_nota(venda: VendaRequest, db: Session = Depends(get_db)):
    try:
        # 1. Calcula totais
        total_produtos = sum(p.quantidade * p.valor_unitario for p in venda.produtos)
        
        # 2. Cria registro da venda no banco (status pendente)
        nova_venda = Venda(
            pdv_id=venda.pdv_id,
            numero_caixa=venda.numero_caixa,
            cliente_cpf=venda.cliente_cpf,
            forma_pagamento=venda.forma_pagamento,
            total=total_produtos,
            status="processando"
        )
        db.add(nova_venda)
        db.flush()  # Pega o ID sem commitar ainda

        # 3. Salva os itens da venda
        for item in venda.produtos:
            item_venda = ItemVenda(
                venda_id=nova_venda.id,
                produto_codigo=item.codigo,
                descricao=item.descricao,
                quantidade=item.quantidade,
                valor_unitario=item.valor_unitario,
                valor_total=item.quantidade * item.valor_unitario
            )
            db.add(item_venda)
        
        db.commit()
        db.refresh(nova_venda)

        # 4. --- EMISSÃO FISCAL (PyNFe) OU SIMULAÇÃO ---
        chave_acesso = None
        protocolo = None
        danfe_pdf = None
        status_nota = "autorizada" if CERT_PATH else "simulada"

        if CERT_PATH and os.path.exists(CERT_PATH):
            # Tenta emitir de verdade com PyNFe
            try:
                from pynfe.processamento import Processador
                from pynfe.entidades import NotaFiscal, Produto as PynfeProduto
                from pynfe.utils import Configuracao

                # Configuração para homologação (ambiente=2)
                config = Configuracao(
                    certificado=CERT_PATH,
                    senha=CERT_PASS,
                    ambiente=2,  # 1=Produção, 2=Homologação
                    uf="SP"  # Altere para seu estado
                )

                # Cria a nota fiscal
                nf = NotaFiscal(
                    natureza_operacao="Venda de mercadoria",
                    modelo=65,  # NFC-e
                    serie=1,
                    numero_nf=1,  # Na prática, busque o último número no banco
                    data_emissao=datetime.now(),
                    uf="SP",
                    municipio="SAO PAULO",
                    cnpj_emitente="12345678000199",  # SEU CNPJ AQUI
                    razao_social="Minha Loja PoC",
                    nome_fantasia="Loja PoC",
                    logradouro="Rua Teste, 123",
                    numero="123",
                    bairro="Centro",
                    cep="01000-000",
                    municipio_ibge="3550308",
                    uf_ibge="35",
                    telefone="1199999999",
                )

                # Adiciona os produtos
                for item in venda.produtos:
                    nf.adicionar_produto(
                        PynfeProduto(
                            codigo=item.codigo,
                            descricao=item.descricao,
                            quantidade=item.quantidade,
                            valor_unitario=item.valor_unitario,
                        )
                    )

                # Adiciona formas de pagamento (simplificado)
                nf.adicionar_forma_pagamento(meio_pagamento="01", valor=total_produtos)

                # Processa a emissão
                processador = Processador(config, nf)
                resposta = processador.emitir()

                chave_acesso = resposta.chave
                protocolo = resposta.protocolo
                status_nota = "autorizada"
                danfe_pdf = resposta.danfe

            except Exception as e:
                status_nota = f"erro_emissao: {str(e)}"
                db.rollback()
                raise HTTPException(status_code=500, detail=f"Erro ao emitir nota: {str(e)}")

        else:
            # --- SIMULAÇÃO (para testar sem certificado) ---
            chave_acesso = "352406" + "0" * 38
            protocolo = "123456789012345"
            danfe_pdf = None
            status_nota = "simulada"
            print("⚠️ SEM CERTIFICADO. Nota SIMULADA gerada.")

        # 5. Atualiza a venda com a chave e status
        nova_venda.chave_acesso = chave_acesso
        nova_venda.status = status_nota
        db.commit()
        db.refresh(nova_venda)

        # 6. Retorna para o PDV em C
        return {
            "status": status_nota,
            "chave_acesso": chave_acesso,
            "protocolo": protocolo,
            "total": total_produtos,
            "venda_id": nova_venda.id,
            "danfe_base64": danfe_pdf,
            "mensagem": "Nota emitida com sucesso!" if "autorizada" in status_nota else f"Simulação (sem certificado)"
        }

    except Exception as e:
        db.rollback()
        raise HTTPException(status_code=500, detail=f"Erro interno: {str(e)}")

        import json
import os
from datetime import datetime, timedelta
import requests

# Arquivo onde guardamos o cache da licença
CACHE_FILE = "license_cache.json"
# Período de graça (dias) – se não conseguir validar com a nuvem
GRACE_DAYS = 7

def carregar_cache_licenca():
    if os.path.exists(CACHE_FILE):
        with open(CACHE_FILE, "r") as f:
            return json.load(f)
    return None

def salvar_cache_licenca(dados):
    with open(CACHE_FILE, "w") as f:
        json.dump(dados, f)

def validar_licenca_com_cache(chave_licenca, fingerprint):
    cache = carregar_cache_licenca()
    
    # Se o cache existe e é válido
    if cache and cache.get("status") == "valid":
        # Verifica se ainda está dentro da data de expiração
        expiracao = datetime.fromisoformat(cache.get("expiracao", "2000-01-01"))
        if datetime.now() < expiracao:
            return cache  # Válido
    
    # Se não tem cache ou expirou, tenta validar com a nuvem
    try:
        url = os.getenv("RENDER_VALIDATE_URL", "https://seu-backend-render.com/validar_licenca")
        payload = {"chave_licenca": chave_licenca, "fingerprint": fingerprint}
        response = requests.post(url, json=payload, timeout=5)
        if response.status_code == 200:
            dados = response.json()
            if dados.get("status") == "valid":
                # Adiciona uma data de expiração para o cache (ex: 24 horas)
                dados["expiracao"] = (datetime.now() + timedelta(hours=24)).isoformat()
                salvar_cache_licenca(dados)
                return dados
    except Exception as e:
        # Se a nuvem não responder e o cache existir, entra em período de graça
        if cache and cache.get("status") == "valid":
            # Verifica se o cache tem data de "ultima_validação" para contar os dias de graça
            ultima_val = cache.get("ultima_validacao", None)
            if ultima_val:
                ultima = datetime.fromisoformat(ultima_val)
                if datetime.now() < ultima + timedelta(days=GRACE_DAYS):
                    # Renova o cache (mantém válido)
                    cache["expiracao"] = (datetime.now() + timedelta(hours=24)).isoformat()
                    salvar_cache_licenca(cache)
                    return cache
    
    # Se chegou aqui, a licença não é válida
    return {"status": "invalid"}

@app.post("/validar_licenca_local")
async def validar_licenca_local(dados: LicencaRequest):
    resultado = validar_licenca_com_cache(dados.chave_licenca, dados.fingerprint_maquina)
    if resultado.get("status") == "valid":
        # Gera um token JWT local para o PDV usar
        token = jwt.encode(
            {"chave": dados.chave_licenca, "exp": datetime.utcnow() + timedelta(hours=24)},
            JWT_SECRET,
            algorithm="HS256"
        )
        return {"status": "valid", "store_name": resultado.get("store_name"), "access_token": token}
    else:
        raise HTTPException(status_code=403, detail="Licença inválida ou expirada")

# ====================
# LISTAGEM DE VENDAS (debug)
# ====================

@app.get("/vendas")
async def listar_vendas(db: Session = Depends(get_db)):
    vendas = db.query(Venda).order_by(Venda.id.desc()).limit(10).all()
    return vendas



# ====================
# INICIALIZAÇÃO
# ====================

if __name__ == "__main__":
    import uvicorn
    uvicorn.run("app.main:app", host="0.0.0.0", port=8000, reload=True)