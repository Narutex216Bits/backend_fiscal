# app/database.py
import os  # <--- ISSO ESTAVA FALTANDO!
from sqlalchemy import create_engine, Column, Integer, String, Float, DateTime, ForeignKey
from sqlalchemy.ext.declarative import declarative_base
from sqlalchemy.orm import sessionmaker, relationship
from datetime import datetime
from dotenv import load_dotenv  # <--- Para carregar o .env

# Carrega as variáveis do arquivo .env
load_dotenv()

# Pega a URL do banco da variável de ambiente, ou usa SQLite como fallback
DATABASE_URL = os.getenv("DATABASE_URL", "sqlite:///./pdv.db")

# Configuração específica para SQLite (se for o caso)
connect_args = {}
if DATABASE_URL.startswith("sqlite"):
    connect_args = {"check_same_thread": False}

# Cria o engine
engine = create_engine(DATABASE_URL, connect_args=connect_args)

# Sessão
SessionLocal = sessionmaker(autocommit=False, autoflush=False, bind=engine)

# Base para os modelos
Base = declarative_base()

# --- Modelos das tabelas ---
class Produto(Base):
    __tablename__ = "produtos"

    id = Column(Integer, primary_key=True, index=True)
    codigo = Column(String(50), unique=True, index=True)
    descricao = Column(String(255))
    preco = Column(Float)
    estoque = Column(Float, default=0)

class Venda(Base):
    __tablename__ = "vendas"

    id = Column(Integer, primary_key=True, index=True)
    pdv_id = Column(String(50))
    numero_caixa = Column(Integer)
    cliente_cpf = Column(String(14), nullable=True)
    forma_pagamento = Column(String(50))
    total = Column(Float)
    chave_acesso = Column(String(44), unique=True, nullable=True)
    status = Column(String(20), default="pendente")
    created_at = Column(DateTime, default=datetime.utcnow)

class ItemVenda(Base):
    __tablename__ = "itens_venda"

    id = Column(Integer, primary_key=True, index=True)
    venda_id = Column(Integer, ForeignKey("vendas.id"))
    produto_codigo = Column(String(50))
    descricao = Column(String(255))
    quantidade = Column(Float)
    valor_unitario = Column(Float)
    valor_total = Column(Float)

# Cria as tabelas (se não existirem)
Base.metadata.create_all(bind=engine)

# Função para obter a sessão do banco (dependência do FastAPI)
def get_db():
    db = SessionLocal()
    try:
        yield db
    finally:
        db.close()