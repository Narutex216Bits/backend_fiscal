// src/api.c
#include <curl/curl.h>
#include <string.h>
#include <stdlib.h>
#include <json-c/json.h>
#include "config.h"
#include "api.h"   // <-- ESSENCIAL: inclui as declarações

// Estrutura para capturar resposta
struct MemoryStruct {
    char *memory;
    size_t size;
};

// Callback para escrita
static size_t WriteMemoryCallback(void *contents, size_t size, size_t nmemb, void *userp) {
    size_t realsize = size * nmemb;
    struct MemoryStruct *mem = (struct MemoryStruct *)userp;

    char *ptr = realloc(mem->memory, mem->size + realsize + 1);
    if(!ptr) return 0;

    mem->memory = ptr;
    memcpy(&(mem->memory[mem->size]), contents, realsize);
    mem->size += realsize;
    mem->memory[mem->size] = 0;

    return realsize;
}

// =====================================================
// FUNÇÕES BÁSICAS HTTP (GET e POST)
// =====================================================

char* fazer_get(const char *url) {
    CURL *curl;
    struct MemoryStruct chunk;
    chunk.memory = malloc(1);
    chunk.size = 0;

    curl_global_init(CURL_GLOBAL_DEFAULT);
    curl = curl_easy_init();

    if(curl) {
        curl_easy_setopt(curl, CURLOPT_URL, url);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteMemoryCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&chunk);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 5L);

        CURLcode res = curl_easy_perform(curl);
        if(res != CURLE_OK) {
            free(chunk.memory);
            chunk.memory = strdup("{\"erro\":\"Falha na conexão\"}");
            chunk.size = strlen(chunk.memory);
        }

        curl_easy_cleanup(curl);
    }

    curl_global_cleanup();
    return chunk.memory;
}

char* fazer_post(const char *url, const char *json_data, const char *token) {
    CURL *curl;
    struct MemoryStruct chunk;
    chunk.memory = malloc(1);
    chunk.size = 0;

    curl_global_init(CURL_GLOBAL_DEFAULT);
    curl = curl_easy_init();

    if(curl) {
        struct curl_slist *headers = NULL;
        headers = curl_slist_append(headers, "Content-Type: application/json");
        
        if(token) {
            char auth_header[256];
            snprintf(auth_header, sizeof(auth_header), "Authorization: Bearer %s", token);
            headers = curl_slist_append(headers, auth_header);
        }

        curl_easy_setopt(curl, CURLOPT_URL, url);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, json_data);
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteMemoryCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&chunk);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);

        CURLcode res = curl_easy_perform(curl);
        if(res != CURLE_OK) {
            free(chunk.memory);
            chunk.memory = strdup("{\"erro\":\"Falha na requisição\"}");
            chunk.size = strlen(chunk.memory);
        }

        curl_easy_cleanup(curl);
        curl_slist_free_all(headers);
    }

    curl_global_cleanup();
    return chunk.memory;
}

// =====================================================
// VARIÁVEL GLOBAL PARA URL DINÂMICA (definida aqui)
// =====================================================
static char current_server_url[256] = "http://localhost:8000";

void set_server_url(const char *url) {
    if (!url) return;
    strncpy(current_server_url, url, sizeof(current_server_url) - 1);
    current_server_url[sizeof(current_server_url) - 1] = '\0';
}

// =====================================================
// FUNÇÕES DA API (usam current_server_url)
// =====================================================

char* api_listar_produtos() {
    char url[512];
    snprintf(url, sizeof(url), "%s%s", current_server_url, ENDPOINT_PRODUTOS);
    return fazer_get(url);
}

char* api_buscar_produto(const char *codigo) {
    if (!codigo || strlen(codigo) == 0) return strdup("{\"erro\":\"Código vazio\"}");
    char url[512];
    snprintf(url, sizeof(url), "%s/produtos/%s", current_server_url, codigo);
    return fazer_get(url);
}

char* api_emitir_nota(const char *json_venda, const char *token) {
    char url[512];
    snprintf(url, sizeof(url), "%s%s", current_server_url, ENDPOINT_EMITIR_NOTA);
    return fazer_post(url, json_venda, token);
}

char* api_validar_licenca(const char *chave, const char *fingerprint) {
    char url[512];
    char json[512];
    snprintf(url, sizeof(url), "%s%s", current_server_url, ENDPOINT_VALIDAR_LICENCA);
    snprintf(json, sizeof(json), 
             "{\"chave_licenca\":\"%s\", \"fingerprint_maquina\":\"%s\"}",
             chave, fingerprint);
    return fazer_post(url, json, NULL);
}

// src/api.c (adicione no final)
char* api_obter_configuracoes() {
    char url[512];
    snprintf(url, sizeof(url), "%s/configuracoes", current_server_url);
    return fazer_get(url);
}

char* api_salvar_configuracoes(const char *json_data) {
    char url[512];
    snprintf(url, sizeof(url), "%s/configuracoes", current_server_url);
    return fazer_post(url, json_data, NULL);
}

