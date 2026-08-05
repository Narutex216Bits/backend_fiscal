// pdv_main.c - PDV Leve em C/GTK + libcurl
#include <gtk/gtk.h>
#include <curl/curl.h>
#include <string.h>
#include <stdlib.h>
#include <json-c/json.h> // Biblioteca para montar JSON (vamos precisar instalar)

// Estrutura para guardar os dados da venda
typedef struct {
    GtkWidget *entry_codigo;
    GtkWidget *spin_qtde;
    GtkWidget *label_total;
    GtkWidget *text_view_log;
    double total;
} PDVData;

// Estrutura para capturar a resposta do servidor
struct MemoryStruct {
    char *memory;
    size_t size;
};

// Callback para escrever a resposta do servidor
static size_t WriteMemoryCallback(void *contents, size_t size, size_t nmemb, void *userp) {
    size_t realsize = size * nmemb;
    struct MemoryStruct *mem = (struct MemoryStruct *)userp;

    char *ptr = realloc(mem->memory, mem->size + realsize + 1);
    if(!ptr) {
        printf("not enough memory (realloc returned NULL)\n");
        return 0;
    }

    mem->memory = ptr;
    memcpy(&(mem->memory[mem->size]), contents, realsize);
    mem->size += realsize;
    mem->memory[mem->size] = 0;

    return realsize;
}

// Função que envia a venda para o servidor Python (FastAPI)
void enviar_venda(GtkWidget *widget, gpointer data) {
    PDVData *pdv = (PDVData *)data;
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(pdv->text_view_log));

    // 1. Monta o JSON (simplificado para testes - depois pegamos da lista de produtos)
    char *json_payload = 
        "{"
        "\"pdv_id\": \"PDV-C-TESTE\","
        "\"numero_caixa\": 1,"
        "\"cliente_cpf\": null,"
        "\"forma_pagamento\": \"Dinheiro\","
        "\"produtos\": ["
            "{\"codigo\": \"001\", \"descricao\": \"Arroz 5kg\", \"quantidade\": 2, \"valor_unitario\": 25.90}"
        "]"
        "}";

    // 2. Configura o libcurl
    CURL *curl_handle;
    CURLcode res;
    struct MemoryStruct chunk;
    chunk.memory = malloc(1);
    chunk.size = 0;

    curl_global_init(CURL_GLOBAL_ALL);
    curl_handle = curl_easy_init();

    if(curl_handle) {
        struct curl_slist *headers = NULL;
        headers = curl_slist_append(headers, "Content-Type: application/json");
        curl_easy_setopt(curl_handle, CURLOPT_URL, "http://localhost:8000/emitir_nota");
        curl_easy_setopt(curl_handle, CURLOPT_POSTFIELDS, json_payload);
        curl_easy_setopt(curl_handle, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(curl_handle, CURLOPT_WRITEFUNCTION, WriteMemoryCallback);
        curl_easy_setopt(curl_handle, CURLOPT_WRITEDATA, (void *)&chunk);
        curl_easy_setopt(curl_handle, CURLOPT_TIMEOUT, 10L); // Timeout de 10 seg

        // Executa a requisição
        res = curl_easy_perform(curl_handle);

        // Exibe no log (TextView)
        GtkTextIter iter;
        gtk_text_buffer_get_end_iter(buffer, &iter);
        
        if(res != CURLE_OK) {
            char msg[256];
            sprintf(msg, "❌ ERRO: %s\n", curl_easy_strerror(res));
            gtk_text_buffer_insert(buffer, &iter, msg, -1);
        } else {
            char msg[512];
            sprintf(msg, "✅ Resposta do Servidor:\n%s\n", chunk.memory);
            gtk_text_buffer_insert(buffer, &iter, msg, -1);
            
            // Atualiza total (simples, só para demonstrar)
            pdv->total += 25.90 * 2;
            char total_text[50];
            sprintf(total_text, "Total: R$ %.2f", pdv->total);
            gtk_label_set_text(GTK_LABEL(pdv->label_total), total_text);
        }

        // Limpeza
        curl_easy_cleanup(curl_handle);
        curl_slist_free_all(headers);
    }

    free(chunk.memory);
    curl_global_cleanup();
}

// Função para adicionar produto à lista (mock, só para teste)
void adicionar_produto(GtkWidget *widget, gpointer data) {
    PDVData *pdv = (PDVData *)data;
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(pdv->text_view_log));
    GtkTextIter iter;
    gtk_text_buffer_get_end_iter(buffer, &iter);
    gtk_text_buffer_insert(buffer, &iter, "🔹 Produto Adicionado: Arroz 5kg x 2\n", -1);
}

// Função principal que cria a janela GTK
int main(int argc, char *argv[]) {
    GtkWidget *window;
    GtkWidget *vbox, *hbox;
    GtkWidget *grid;
    GtkWidget *btn_adicionar, *btn_finalizar;
    GtkWidget *label_total;
    GtkWidget *scrolled_window;
    GtkWidget *text_view_log;

    gtk_init(&argc, &argv);

    // Aloca os dados do PDV
    PDVData *pdv_data = g_malloc0(sizeof(PDVData));

    // Cria a janela principal
    window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window), "PDV Leve - C/GTK + Python");
    gtk_window_set_default_size(GTK_WINDOW(window), 600, 400);
    gtk_window_set_position(GTK_WINDOW(window), GTK_WIN_POS_CENTER);
    g_signal_connect(window, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    // Container principal
    vbox = gtk_vbox_new(FALSE, 5);
    gtk_container_add(GTK_CONTAINER(window), vbox);

    // Grid para entrada de dados
    grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 5);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 5);
    gtk_box_pack_start(GTK_BOX(vbox), grid, FALSE, FALSE, 5);

    // Código do produto
    GtkWidget *label_codigo = gtk_label_new("Código:");
    gtk_grid_attach(GTK_GRID(grid), label_codigo, 0, 0, 1, 1);
    pdv_data->entry_codigo = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(pdv_data->entry_codigo), "001");
    gtk_grid_attach(GTK_GRID(grid), pdv_data->entry_codigo, 1, 0, 1, 1);

    // Quantidade
    GtkWidget *label_qtde = gtk_label_new("Qtd:");
    gtk_grid_attach(GTK_GRID(grid), label_qtde, 2, 0, 1, 1);
    pdv_data->spin_qtde = gtk_spin_button_new_with_range(1, 999, 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(pdv_data->spin_qtde), 1);
    gtk_grid_attach(GTK_GRID(grid), pdv_data->spin_qtde, 3, 0, 1, 1);

    // Botões
    btn_adicionar = gtk_button_new_with_label("Adicionar Produto");
    g_signal_connect(btn_adicionar, "clicked", G_CALLBACK(adicionar_produto), pdv_data);
    gtk_grid_attach(GTK_GRID(grid), btn_adicionar, 0, 1, 2, 1);

    btn_finalizar = gtk_button_new_with_label("💳 Finalizar Venda");
    g_signal_connect(btn_finalizar, "clicked", G_CALLBACK(enviar_venda), pdv_data);
    gtk_grid_attach(GTK_GRID(grid), btn_finalizar, 2, 1, 2, 1);

    // Total
    pdv_data->total = 0;
    label_total = gtk_label_new("Total: R$ 0.00");
    pdv_data->label_total = label_total;
    gtk_grid_attach(GTK_GRID(grid), label_total, 0, 2, 4, 1);

    // Área de Log (Scroll)
    scrolled_window = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled_window), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_box_pack_start(GTK_BOX(vbox), scrolled_window, TRUE, TRUE, 5);

    text_view_log = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(text_view_log), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(text_view_log), GTK_WRAP_WORD);
    pdv_data->text_view_log = text_view_log;
    gtk_container_add(GTK_CONTAINER(scrolled_window), text_view_log);

    // Log de boas-vindas
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(text_view_log));
    GtkTextIter iter;
    gtk_text_buffer_get_end_iter(buffer, &iter);
    gtk_text_buffer_insert(buffer, &iter, "🚀 PDV Leve Iniciado! Conectado ao servidor Python.\n", -1);

    // Mostra tudo
    gtk_widget_show_all(window);
    gtk_main();

    g_free(pdv_data);
    return 0;
}