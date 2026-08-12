# app/models.py
from pydantic import BaseModel
from typing import Optional, List

class ProdutoItem(BaseModel):
    codigo: str
    descricao: str
    quantidade: float
    valor_unitario: float

class VendaRequest(BaseModel):
    pdv_id: str
    numero_caixa: int
    cliente_cpf: Optional[str] = None
    produtos: List[ProdutoItem]
    forma_pagamento: str

class LicencaRequest(BaseModel):
    chave_licenca: str
    fingerprint_maquina: str