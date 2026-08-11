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
import requests
import threading
import time

# Importa nossos módulos (incluindo Configuracao)
from app.database import get_db, SessionLocal, Venda, ItemVenda, Produto, Configuracao, engine
from app.models import VendaRequest, LicencaRequest, ProdutoItem

load_dotenv()

# ====================
# CRIAÇÃO DA APLICAÇÃO FASTAPI
# ====================
app = FastAPI(
    title="Backend Fiscal PDV - PoC com PyNFe",
    description="Emite NFC-e (homologação) com Python",
    version="1.0.0"
)

# CORS
app.add_middleware(
    CORSMiddleware,
    allow_origins=["*"],
    allow_credentials=True,
    allow_methods=["*"],
    allow_headers=["*"],
)

JWT_SECRET = os.getenv("JWT_SECRET", "super_secret_change_me")
CERT_PATH = os.getenv("CERTIFICADO_PATH", None)
CERT_PASS = os.getenv("CERTIFICADO_SENHA", "")

# ====================
# MODELOS PYDANTIC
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

class ConfiguracaoEmpresa(BaseModel):
    cnpj: str
    razao_social: str
    nome_fantasia: str
    inscricao_estadual: str
    logradouro: str
    numero: str
    bairro: str
    cidade: str
    uf: str
    cep: str
    telefone: str
    certificado_path: Optional[str] = None
    certificado_senha: Optional[str] = None

# ====================
# FUNÇÕES DE VALIDAÇÃO DE LICENÇA COM CACHE
# ====================
CACHE_FILE = "license_cache.json"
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
    
    if cache and cache.get("status") == "valid":
        expiracao = datetime.fromisoformat(cache.get("expiracao", "2000-01-01"))
        if datetime.now() < expiracao:
            return cache
    
    try:
        url = os.getenv("RENDER_VALIDATE_URL", "https://seu-backend-render.com/validar_licenca")
        payload = {"chave_licenca": chave_licenca, "fingerprint": fingerprint}
        response = requests.post(url, json=payload, timeout=5)
        if response.status_code == 200:
            dados = response.json()
            if dados.get("status") == "valid":
                dados["expiracao"] = (datetime.now() + timedelta(hours=24)).isoformat()
                dados["ultima_validacao"] = datetime.now().isoformat()
                salvar_cache_licenca(dados)
                return dados
    except Exception as e:
        if cache and cache.get("status") == "valid":
            ultima_val = cache.get("ultima_validacao", None)
            if ultima_val:
                ultima = datetime.fromisoformat(ultima_val)
                if datetime.now() < ultima + timedelta(days=GRACE_DAYS):
                    cache["expiracao"] = (datetime.now() + timedelta(hours=24)).isoformat()
                    salvar_cache_licenca(cache)
                    return cache
    
    return {"status": "invalid"}

# ====================
# TAREFA EM BACKGROUND PARA REEMITIR NOTAS PENDENTES
# ====================
def reemitir_notas_pendentes():
    while True:
        try:
            db = SessionLocal()
            pendentes = db.query(Venda).filter(Venda.status == 'pendente').all()
            for venda in pendentes:
                print(f"🔄 Reemitindo venda {venda.id}...")
                # Implementar lógica de reemissão (com PyNFe ou simulação)
            db.close()
        except Exception as e:
            print(f"Erro na reemissão: {e}")
        time.sleep(300)  # 5 minutos

@app.on_event("startup")
def start_background_tasks():
    thread = threading.Thread(target=reemitir_notas_pendentes, daemon=True)
    thread.start()

# ====================
# ENDPOINTS DE PRODUTOS
# ====================
@app.get("/produtos")
async def listar_produtos(db: Session = Depends(get_db)):
    produtos = db.query(Produto).all()
    return produtos

@app.post("/produtos")
async def criar_produto(produto: ProdutoCreate, db: Session = Depends(get_db)):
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
    produto = db.query(Produto).filter(Produto.codigo == codigo).first()
    if not produto:
        raise HTTPException(status_code=404, detail="Produto não encontrado")
    return produto

@app.put("/produtos/{codigo}")
async def atualizar_produto(codigo: str, dados: ProdutoUpdate, db: Session = Depends(get_db)):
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
# VALIDAÇÃO DE LICENÇA (via cache + Firebase)
# ====================
@app.post("/validar_licenca_local")
async def validar_licenca_local(dados: LicencaRequest):
    resultado = validar_licenca_com_cache(dados.chave_licenca, dados.fingerprint_maquina)
    if resultado.get("status") == "valid":
        token = jwt.encode(
            {"chave": dados.chave_licenca, "exp": datetime.utcnow() + timedelta(hours=24)},
            JWT_SECRET,
            algorithm="HS256"
        )
        return {"status": "valid", "store_name": resultado.get("store_name"), "access_token": token}
    else:
        raise HTTPException(status_code=403, detail="Licença inválida ou expirada")

# ====================
# EMISSÃO DE NOTA FISCAL
# ====================
@app.post("/emitir_nota")
async def emitir_nota(venda: VendaRequest, db: Session = Depends(get_db)):
    try:
        total_produtos = sum(p.quantidade * p.valor_unitario for p in venda.produtos)
        
        nova_venda = Venda(
            pdv_id=venda.pdv_id,
            numero_caixa=venda.numero_caixa,
            cliente_cpf=venda.cliente_cpf,
            forma_pagamento=venda.forma_pagamento,
            total=total_produtos,
            status="processando"
        )
        db.add(nova_venda)
        db.flush()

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

        chave_acesso = None
        protocolo = None
        danfe_pdf = None
        status_nota = "autorizada" if CERT_PATH else "simulada"

        if CERT_PATH and os.path.exists(CERT_PATH):
            try:
                from pynfe.processamento import Processador
                from pynfe.entidades import NotaFiscal, Produto as PynfeProduto
                from pynfe.utils import Configuracao

                config = Configuracao(
                    certificado=CERT_PATH,
                    senha=CERT_PASS,
                    ambiente=2,
                    uf="SP"
                )

                nf = NotaFiscal(
                    natureza_operacao="Venda de mercadoria",
                    modelo=65,
                    serie=1,
                    numero_nf=1,
                    data_emissao=datetime.now(),
                    uf="SP",
                    municipio="SAO PAULO",
                    cnpj_emitente="12345678000199",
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

                for item in venda.produtos:
                    nf.adicionar_produto(
                        PynfeProduto(
                            codigo=item.codigo,
                            descricao=item.descricao,
                            quantidade=item.quantidade,
                            valor_unitario=item.valor_unitario,
                        )
                    )

                nf.adicionar_forma_pagamento(meio_pagamento="01", valor=total_produtos)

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
            timestamp = datetime.now().strftime("%Y%m%d%H%M%S%f")
            chave_acesso = f"352406{timestamp:0<38}"[:44]
            protocolo = "123456789012345"
            danfe_pdf = None
            status_nota = "simulada"
            print("⚠️ SEM CERTIFICADO. Nota SIMULADA gerada.")

        nova_venda.chave_acesso = chave_acesso
        nova_venda.status = status_nota
        db.commit()
        db.refresh(nova_venda)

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

# ====================
# ENDPOINTS DE CONFIGURAÇÃO DA EMPRESA (suporta PUT e POST)
# ====================
@app.get("/configuracoes")
async def obter_configuracoes(db: Session = Depends(get_db)):
    """Retorna as configurações da empresa salvas no banco"""
    configs = db.query(Configuracao).all()
    result = {}
    for c in configs:
        result[c.chave] = c.valor
    return result

@app.put("/configuracoes")
@app.post("/configuracoes")
async def atualizar_configuracoes(dados: ConfiguracaoEmpresa, db: Session = Depends(get_db)):
    """Salva as configurações da empresa no banco (suporta PUT e POST)"""
    dados_dict = dados.dict()
    
    for chave, valor in dados_dict.items():
        if valor is not None:
            config = db.query(Configuracao).filter(Configuracao.chave == chave).first()
            if config:
                config.valor = str(valor)
            else:
                nova_config = Configuracao(chave=chave, valor=str(valor))
                db.add(nova_config)
    
    db.commit()
    return {"status": "Configurações salvas com sucesso!"}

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