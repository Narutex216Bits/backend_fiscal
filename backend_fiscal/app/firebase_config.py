from app.firebase_config import db as firestore_db
import json
import os
from datetime import datetime, timedelta

CACHE_FILE = "license_cache.json"
GRACE_DAYS = 7

def carregar_cache():
    if os.path.exists(CACHE_FILE):
        with open(CACHE_FILE, "r") as f:
            return json.load(f)
    return None

def salvar_cache(dados):
    with open(CACHE_FILE, "w") as f:
        json.dump(dados, f, default=str)

def validar_licenca_firebase(chave_licenca, fingerprint):
    """Consulta o Firestore para validar a licença."""
    if firestore_db is None:
        return None  # Firebase não configurado
    
    try:
        licencas_ref = firestore_db.collection("licencas")
        query = licencas_ref.where("chave", "==", chave_licenca).limit(1)
        docs = query.get()
        
        if not docs:
            return None
        
        doc = docs[0]
        dados = doc.to_dict()
        
        # Verifica se o fingerprint bate (se estiver cadastrado)
        if dados.get("fingerprint") and dados.get("fingerprint") != fingerprint:
            return None
        
        # Verifica se está ativa
        if dados.get("status") != "ativa":
            return None
        
        # Verifica se não expirou
        expiracao = dados.get("data_expiracao")
        if isinstance(expiracao, datetime):
            if datetime.now() > expiracao:
                return None
        elif expiracao:  # se for string, converte
            if datetime.now() > datetime.fromisoformat(expiracao):
                return None
        
        # Se passou em todas as verificações, retorna os dados
        return {
            "status": "valid",
            "store_name": dados.get("store_name", "Loja"),
            "expiracao": (datetime.now() + timedelta(days=30)).isoformat()
        }
    except Exception as e:
        print(f"⚠️ Erro ao consultar Firebase: {e}")
        return None

def obter_validacao_licenca(chave_licenca, fingerprint):
    """Retorna a validação da licença usando cache + Firebase."""
    
    # 1. Tenta o cache local
    cache = carregar_cache()
    if cache and cache.get("status") == "valid":
        # Verifica se o cache ainda é válido (data de expiração)
        expiracao_cache = cache.get("expiracao")
        if expiracao_cache and datetime.now() < datetime.fromisoformat(expiracao_cache):
            return cache
    
    # 2. Se não tem cache válido, consulta o Firebase (online)
    dados_firebase = validar_licenca_firebase(chave_licenca, fingerprint)
    if dados_firebase:
        # Salva no cache com uma expiração de 24 horas
        dados_firebase["expiracao"] = (datetime.now() + timedelta(hours=24)).isoformat()
        salvar_cache(dados_firebase)
        return dados_firebase
    
    # 3. Se o Firebase falhou, mas temos um cache antigo, entra em período de graça
    if cache and cache.get("status") == "valid":
        ultima_validacao = cache.get("ultima_validacao")
        if ultima_validacao:
            ultima = datetime.fromisoformat(ultima_validacao)
            if datetime.now() < ultima + timedelta(days=GRACE_DAYS):
                # Renova o cache por mais 24h
                cache["expiracao"] = (datetime.now() + timedelta(hours=24)).isoformat()
                salvar_cache(cache)
                return cache
    
    # 4. Nenhuma validação possível
    return None

    @app.post("/validar_licenca_local")
async def validar_licenca_local(dados: LicencaRequest):
    resultado = obter_validacao_licenca(dados.chave_licenca, dados.fingerprint_maquina)
    if resultado:
        token = jwt.encode(
            {
                "chave": dados.chave_licenca,
                "store_name": resultado.get("store_name"),
                "exp": datetime.utcnow() + timedelta(hours=24)
            },
            JWT_SECRET,
            algorithm="HS256"
        )
        return {
            "status": "valid",
            "store_name": resultado.get("store_name"),
            "access_token": token
        }
    raise HTTPException(status_code=403, detail="Licença inválida ou expirada")