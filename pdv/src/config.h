// src/config.h
#ifndef CONFIG_H
#define CONFIG_H

#define SERVER_URL "http://localhost:8000"
#define ENDPOINT_PRODUTOS "/produtos"
#define ENDPOINT_BUSCAR_PRODUTO "/produtos/%s"   // <-- NOVO
#define ENDPOINT_EMITIR_NOTA "/emitir_nota"
#define ENDPOINT_VALIDAR_LICENCA "/validar_licenca_local"

#define TOKEN_FILE "/tmp/nexusfiscal_token.json"

#endif