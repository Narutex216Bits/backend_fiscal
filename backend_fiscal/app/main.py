from fastapi import FastAPI, HTTPException, Depends
from fastapi.middleware.cors import CORSMiddleware
from pydantic import BaseModel
from typing import Optional
from datetime import datetime, timedelta
import jwt
import os
from dotenv import load_dotenv

# Carrega variáveis do arquivo .env
load_dotenv()

# Inicializa o app
app = FastAPI(
    title="Backend Fiscal PDV - C/GTK",
    description="Servidor para emissão de notas e validação de licenças",
    version="1.0.0"
)

# Libera CORS para o PDV em C/GTK (Windows) se conectar
app.add_middleware(
    CORSMiddleware,
    allow_origins=["*"],  # Em produção, coloque o IP do seu PDV aqui
    allow_credentials=True,
    allow_methods=["*"],
    allow_headers=["*"],
)

# --- Modelos de Dados (O que o PDV em C vai enviar) ---
class ProdutoVenda(BaseModel):
    codigo: str
    descricao: str
    quantidade: float
    valor_unitario: float

class VendaRequest(BaseModel):
    pdv_id: str
    numero_caixa: int
    cliente_cpf: Optional[str] = None
    produtos: list[ProdutoVenda]
    forma_pagamento: str  # Ex: "Dinheiro", "Cartão"

class LicencaRequest(BaseModel):
    chave_licenca: str
    fingerprint_maquina: str  # MAC + HD Serial

# --- Rota de Saúde (para testar se o servidor está no ar) ---
@app.get("/health")
async def health_check():
    return {"status": "online", "timestamp": datetime.now().isoformat()}

# --- Rota de Validação de Licença (SaaS) ---
@app.post("/validar_licenca")
async def validar_licenca(dados: LicencaRequest):
    """
    O PDV em C envia a chave e o fingerprint.
    Aqui você consulta o MariaDB/SQLite.
    """
    # SIMULAÇÃO: Em produção, busque no banco de dados
    # Exemplo de validação fake:
    if dados.chave_licenca == "SAAS-ABCD-1234" and len(dados.fingerprint_maquina) > 5:
        # Gera um token JWT para o PDV usar nas próximas requisições
        payload = {
            "pdv_id": "PDV-001",
            "exp": datetime.utcnow() + timedelta(hours=24)
        }
        token = jwt.encode(payload, os.getenv("JWT_SECRET", "minha_chave_super_secreta"), algorithm="HS256")
        
        return {
            "status": "valid",
            "store_name": "Mercado do Seu Zé",
            "expires_at": "2027-12-31",
            "access_token": token
        }
    else:
        raise HTTPException(status_code=403, detail="Licença inválida ou expirada")

# --- Rota para Emitir Nota Fiscal (NFC-e) ---
@app.post("/emitir_nota")
async def emitir_nota(venda: VendaRequest):
    """
    Recebe a venda do PDV e dispara a emissão da NFC-e.
    """
    # 1. Simula o processamento (aqui você chamará o PyNFe)
    print(f"📥 Recebida venda do PDV: {venda.pdv_id}")
    print(f"🛒 Total de itens: {len(venda.produtos)}")
    
    # 2. Cálculo de totais (exemplo)
    total_produtos = sum(p.quantidade * p.valor_unitario for p in venda.produtos)
    
    # 3. Simula emissão (substitua pelo código do PyNFe depois)
    # from pynfe.processamento import Processador
    # from pynfe.entidades import NotaFiscal, Produto
    # ... seu código fiscal aqui ...
    
    # Retorno simulado para o PDV em C/GTK imprimir o cupom
    return {
        "status": "autorizado",
        "chave_acesso": "35240612345678000123550010000012341012345678",  # Chave fake
        "protocolo": "123456789012345",
        "total": total_produtos,
        "danfe_base64": None,  # Aqui viria o PDF do DANFE em Base64
        "mensagem": "Nota emitida com sucesso (SIMULAÇÃO)"
    }

# --- Inicialização (para rodar com uvicorn) ---
if __name__ == "__main__":
    import uvicorn
    uvicorn.run("app.main:app", host="0.0.0.0", port=8000, reload=True)