// src/interface.c - Versão com Glade (carrega main.glade)
#include <gtk/gtk.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <json-c/json.h>
#include "interface.h"
#include "api.h"
#include "impressao.h"
#include "admin.h"

#define MAX_ITENS 100

typedef struct {
    char codigo[20];
    char descricao[100];
    double quantidade;
    double valor_unitario;
} ItemVenda;

typedef struct {
    GtkWidget *entry_codigo;
    GtkWidget *spin_quantidade;
    GtkWidget *label_total;
    GtkWidget *text_view_log;
    GtkWidget *box_pgto;
    double total_venda;
    int num_itens;
    ItemVenda itens[MAX_ITENS];
} PDVData;

static PDVData *pdv_data = NULL;

void adicionar_item(PDVData *pdv, const char *codigo, const char *descricao,
                     double quantidade, double valor_unitario) {
    if (pdv->num_itens >= MAX_ITENS) {
        GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(pdv->text_view_log));
        GtkTextIter iter;
        gtk_text_buffer_get_end_iter(buffer, &iter);
        gtk_text_buffer_insert(buffer, &iter, "❌ Limite de itens por venda atingido!\n", -1);
        return;
    }
    strncpy(pdv->itens[pdv->num_itens].codigo, codigo, sizeof(pdv->itens[0].codigo)-1);
    strncpy(pdv->itens[pdv->num_itens].descricao, descricao, sizeof(pdv->itens[0].descricao)-1);
    pdv->itens[pdv->num_itens].quantidade = quantidade;
    pdv->itens[pdv->num_itens].valor_unitario = valor_unitario;
    pdv->num_itens++;
    pdv->total_venda += quantidade * valor_unitario;
    char total_str[50];
    snprintf(total_str, sizeof(total_str), "Total: R$ %.2f", pdv->total_venda);
    gtk_label_set_text(GTK_LABEL(pdv->label_total), total_str);
}

void on_adicionar_produto(GtkButton *button, gpointer user_data) {
    PDVData *pdv = (PDVData *)user_data;
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(pdv->text_view_log));
    GtkTextIter iter;
    gtk_text_buffer_get_end_iter(buffer, &iter);

    const char *codigo = gtk_entry_get_text(GTK_ENTRY(pdv->entry_codigo));
    double quantidade = gtk_spin_button_get_value(GTK_SPIN_BUTTON(pdv->spin_quantidade));

    if (strlen(codigo) == 0) {
        gtk_text_buffer_insert(buffer, &iter, "⚠️ Digite um código!\n", -1);
        return;
    }

    char *resposta = api_buscar_produto(codigo);
    if (!resposta) {
        gtk_text_buffer_insert(buffer, &iter, "❌ Erro de conexão com o servidor!\n", -1);
        return;
    }

    struct json_object *parsed = json_tokener_parse(resposta);
    if (parsed == NULL) {
        gtk_text_buffer_insert(buffer, &iter, "❌ Resposta inválida do servidor!\n", -1);
        free(resposta);
        return;
    }

    struct json_object *detail;
    if (json_object_object_get_ex(parsed, "detail", &detail)) {
        const char *msg = json_object_get_string(detail);
        char log[256];
        snprintf(log, sizeof(log), "❌ %s\n", msg);
        gtk_text_buffer_insert(buffer, &iter, log, -1);
        json_object_put(parsed);
        free(resposta);
        return;
    }

    struct json_object *desc_obj, *preco_obj;
    if (!json_object_object_get_ex(parsed, "descricao", &desc_obj) ||
        !json_object_object_get_ex(parsed, "preco", &preco_obj)) {
        gtk_text_buffer_insert(buffer, &iter, "❌ Dados do produto incompletos!\n", -1);
        json_object_put(parsed);
        free(resposta);
        return;
    }

    const char *descricao = json_object_get_string(desc_obj);
    double preco = json_object_get_double(preco_obj);

    adicionar_item(pdv, codigo, descricao, quantidade, preco);

    char msg[256];
    snprintf(msg, sizeof(msg), "🔹 Adicionado: %s x %.2f (R$ %.2f cada)\n", descricao, quantidade, preco);
    gtk_text_buffer_insert(buffer, &iter, msg, -1);

    gtk_entry_set_text(GTK_ENTRY(pdv->entry_codigo), "");
    gtk_widget_grab_focus(pdv->entry_codigo);
    json_object_put(parsed);
    free(resposta);
}

void on_finalizar_venda(GtkButton *button, gpointer user_data) {
    PDVData *pdv = (PDVData *)user_data;
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(pdv->text_view_log));
    GtkTextIter iter;
    gtk_text_buffer_get_end_iter(buffer, &iter);

    if (pdv->num_itens == 0) {
        gtk_text_buffer_insert(buffer, &iter, "⚠️ Nenhum produto adicionado!\n", -1);
        return;
    }

    const char *forma_pagamento = "Dinheiro";
    GtkTreeIter it;
    if (gtk_combo_box_get_active_iter(GTK_COMBO_BOX(pdv->box_pgto), &it)) {
        GtkTreeModel *model = gtk_combo_box_get_model(GTK_COMBO_BOX(pdv->box_pgto));
        gtk_tree_model_get(model, &it, 0, &forma_pagamento, -1);
    }

    struct json_object *root = json_object_new_object();
    json_object_object_add(root, "pdv_id", json_object_new_string("PDV-C-TESTE"));
    json_object_object_add(root, "numero_caixa", json_object_new_int(1));
    json_object_object_add(root, "cliente_cpf", json_object_new_string("12345678909"));
    json_object_object_add(root, "forma_pagamento", json_object_new_string(forma_pagamento));

    struct json_object *produtos = json_object_new_array();
    for (int i = 0; i < pdv->num_itens; i++) {
        struct json_object *item = json_object_new_object();
        json_object_object_add(item, "codigo", json_object_new_string(pdv->itens[i].codigo));
        json_object_object_add(item, "descricao", json_object_new_string(pdv->itens[i].descricao));
        json_object_object_add(item, "quantidade", json_object_new_double(pdv->itens[i].quantidade));
        json_object_object_add(item, "valor_unitario", json_object_new_double(pdv->itens[i].valor_unitario));
        json_object_array_add(produtos, item);
    }
    json_object_object_add(root, "produtos", produtos);

    const char *json_str = json_object_to_json_string(root);

    gtk_text_buffer_insert(buffer, &iter, "⏳ Enviando venda para o servidor...\n", -1);
    char *resposta = api_emitir_nota(json_str, NULL);
    gtk_text_buffer_insert(buffer, &iter, "📥 Resposta do servidor:\n", -1);
    gtk_text_buffer_insert(buffer, &iter, resposta, -1);
    gtk_text_buffer_insert(buffer, &iter, "\n", -1);

    struct json_object *res_parsed = json_tokener_parse(resposta);
    char chave_acesso[128] = "N/A";
    char status[50] = "erro";
    double total = pdv->total_venda;

    if (res_parsed) {
        struct json_object *chave_obj, *status_obj;
        if (json_object_object_get_ex(res_parsed, "chave_acesso", &chave_obj))
            strncpy(chave_acesso, json_object_get_string(chave_obj), sizeof(chave_acesso)-1);
        if (json_object_object_get_ex(res_parsed, "status", &status_obj))
            strncpy(status, json_object_get_string(status_obj), sizeof(status)-1);
        json_object_put(res_parsed);
    }

    char produtos_texto[4096] = "";
    for (int i = 0; i < pdv->num_itens; i++) {
        char linha[256];
        snprintf(linha, sizeof(linha), "%-20s %5.2f  %7.2f  %7.2f\n",
                 pdv->itens[i].descricao,
                 pdv->itens[i].quantidade,
                 pdv->itens[i].valor_unitario,
                 pdv->itens[i].quantidade * pdv->itens[i].valor_unitario);
        strcat(produtos_texto, linha);
    }

    if (strcmp(status, "autorizada") == 0 || strcmp(status, "simulada") == 0) {
        if (imprimir_cupom(chave_acesso, total, produtos_texto, forma_pagamento))
            gtk_text_buffer_insert(buffer, &iter, "🖨️ Cupom impresso com sucesso!\n", -1);
        else
            gtk_text_buffer_insert(buffer, &iter, "❌ Falha ao imprimir cupom!\n", -1);
    } else {
        gtk_text_buffer_insert(buffer, &iter, "⚠️ Nota não autorizada. Cupom não impresso.\n", -1);
    }

    free(resposta);
    json_object_put(root);

    pdv->num_itens = 0;
    pdv->total_venda = 0;
    gtk_label_set_text(GTK_LABEL(pdv->label_total), "Total: R$ 0.00");
    gtk_text_buffer_insert(buffer, &iter, "🔄 Venda finalizada. Pronto para nova venda.\n", -1);
}

void on_abrir_admin(GtkButton *button, gpointer user_data) {
    GtkWidget *window = criar_janela_admin();
    gtk_widget_show_all(window);
}

GtkWidget* criar_janela_principal() {
    GtkBuilder *builder;
    GtkWidget *window;
    GError *error = NULL;

    builder = gtk_builder_new();
    if (!gtk_builder_add_from_file(builder, "main.glade", &error)) {
        g_printerr("❌ Erro ao carregar main.glade: %s\n", error->message);
        g_error_free(error);
        return NULL;
    }

    window = GTK_WIDGET(gtk_builder_get_object(builder, "janela_principal"));
    if (!window) {
        g_printerr("❌ Widget 'janela_principal' não encontrado.\n");
        g_object_unref(builder);
        return NULL;
    }

    pdv_data = g_malloc0(sizeof(PDVData));
    pdv_data->num_itens = 0;
    pdv_data->total_venda = 0;

    pdv_data->entry_codigo = GTK_WIDGET(gtk_builder_get_object(builder, "txt_codigo"));
    pdv_data->spin_quantidade = GTK_WIDGET(gtk_builder_get_object(builder, "spin_quantidade"));
    pdv_data->label_total = GTK_WIDGET(gtk_builder_get_object(builder, "label_total"));
    pdv_data->text_view_log = GTK_WIDGET(gtk_builder_get_object(builder, "textview_log"));
    pdv_data->box_pgto = GTK_WIDGET(gtk_builder_get_object(builder, "box_pgto"));

    if (!pdv_data->entry_codigo || !pdv_data->spin_quantidade || !pdv_data->label_total ||
        !pdv_data->text_view_log || !pdv_data->box_pgto) {
        g_printerr("❌ Algum widget não foi encontrado no Glade.\n");
        g_object_unref(builder);
        free(pdv_data);
        return NULL;
    }

    // Preenche combobox
    GtkListStore *store = gtk_list_store_new(1, G_TYPE_STRING);
    gtk_combo_box_set_model(GTK_COMBO_BOX(pdv_data->box_pgto), GTK_TREE_MODEL(store));
    g_object_unref(store);

    GtkCellRenderer *renderer = gtk_cell_renderer_text_new();
    gtk_cell_layout_pack_start(GTK_CELL_LAYOUT(pdv_data->box_pgto), renderer, TRUE);
    gtk_cell_layout_set_attributes(GTK_CELL_LAYOUT(pdv_data->box_pgto), renderer, "text", 0, NULL);

    GtkTreeIter iter;
    const char *opcoes[] = {"Dinheiro", "Cartão Crédito", "Cartão Débito", "Pix"};
    for (int i = 0; i < 4; i++) {
        gtk_list_store_append(store, &iter);
        gtk_list_store_set(store, &iter, 0, opcoes[i], -1);
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(pdv_data->box_pgto), 0);

    // Conecta sinais
    GtkWidget *btn_add = GTK_WIDGET(gtk_builder_get_object(builder, "btn_adicionar"));
    GtkWidget *btn_final = GTK_WIDGET(gtk_builder_get_object(builder, "btn_finalizar"));
    GtkWidget *btn_admin = GTK_WIDGET(gtk_builder_get_object(builder, "btn_admin"));

    if (btn_add)   g_signal_connect(btn_add, "clicked", G_CALLBACK(on_adicionar_produto), pdv_data);
    if (btn_final) g_signal_connect(btn_final, "clicked", G_CALLBACK(on_finalizar_venda), pdv_data);
    if (btn_admin) g_signal_connect(btn_admin, "clicked", G_CALLBACK(on_abrir_admin), NULL);

    // Mensagem inicial
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(pdv_data->text_view_log));
    GtkTextIter it;
    gtk_text_buffer_get_end_iter(buffer, &it);
    gtk_text_buffer_insert(buffer, &it, "🖥️ NexusFiscal PDV iniciado!\nConecte-se ao servidor local para começar.\n", -1);

    g_object_unref(builder);
    return window;
}