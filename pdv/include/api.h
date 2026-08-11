#ifndef API_H
#define API_H

char* api_listar_produtos();
char* api_buscar_produto(const char *codigo);
char* api_emitir_nota(const char *json_venda, const char *token);
char* api_validar_licenca(const char *chave, const char *fingerprint);
char* api_obter_configuracoes();
char* api_salvar_configuracoes(const char *json_data);
void set_server_url(const char *url);

#endif