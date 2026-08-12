// src/interface.c - Versão MANUAL (com botão Nova Venda)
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
    GtkWidget *combo_pgto;
    double total_venda;
    int num_itens;
    ItemVenda itens[MAX_ITENS];
} PDVData;

static PDVData *pdv_data = NULL;

// Preenche a combobox com opções de pagamento
static void preencher_combo_pagamento(GtkComboBox *combo) {
    GtkListStore *store = gtk_list_store_new(1, G_TYPE_STRING);
    gtk_combo_box_set_model(combo, GTK_TREE_MODEL(store));
    g_object_unref(store);

    GtkCellRenderer *renderer = gtk_cell_renderer_text_new();
    gtk_cell_layout_pack_start(GTK_CELL_LAYOUT(combo), renderer, TRUE);
    gtk_cell_layout_set_attributes(GTK_CELL_LAYOUT(combo), renderer, "text", 0, NULL);

    GtkTreeIter iter;
    const char *opcoes[] = {"Dinheiro", "Cartão Crédito", "Cartão Débito", "Pix"};
    for (int i = 0; i < 4; i++) {
        gtk_list_store_append(store, &iter);
        gtk_list_store_set(store, &iter, 0, opcoes[i], -1);
    }
    gtk_combo_box_set_active(combo, 0);
}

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
    if (gtk_combo_box_get_active_iter(GTK_COMBO_BOX(pdv->combo_pgto), &it)) {
        GtkTreeModel *model = gtk_combo_box_get_model(GTK_COMBO_BOX(pdv->combo_pgto));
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

    // Reseta a venda (já incluso)
    pdv->num_itens = 0;
    pdv->total_venda = 0;
    gtk_label_set_text(GTK_LABEL(pdv->label_total), "Total: R$ 0.00");
    gtk_text_buffer_insert(buffer, &iter, "🔄 Venda finalizada. Pronto para nova venda.\n", -1);
}

// ============================================================
// Função para iniciar uma nova venda (limpa a lista sem enviar)
// ============================================================
void on_nova_venda(GtkButton *button, gpointer user_data) {
    PDVData *pdv = (PDVData *)user_data;
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(pdv->text_view_log));
    GtkTextIter iter;
    gtk_text_buffer_get_end_iter(buffer, &iter);

    pdv->num_itens = 0;
    pdv->total_venda = 0;
    gtk_label_set_text(GTK_LABEL(pdv->label_total), "Total: R$ 0.00");
    gtk_entry_set_text(GTK_ENTRY(pdv->entry_codigo), "");
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(pdv->spin_quantidade), 1);
    gtk_combo_box_set_active(GTK_COMBO_BOX(pdv->combo_pgto), 0);
    gtk_text_buffer_insert(buffer, &iter, "🔄 Nova venda iniciada. Lista limpa.\n", -1);
}

void on_abrir_admin(GtkButton *button, gpointer user_data) {
    GtkWidget *window = criar_janela_admin();
    gtk_widget_show_all(window);
}

GtkWidget* criar_janela_principal() {
    pdv_data = g_malloc0(sizeof(PDVData));
    pdv_data->num_itens = 0;
    pdv_data->total_venda = 0;

    GtkWidget *window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window), "NexusFiscal - PDV");
    gtk_window_set_default_size(GTK_WINDOW(window), 700, 500);
    gtk_window_set_position(GTK_WINDOW(window), GTK_WIN_POS_CENTER);
    g_signal_connect(window, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    gtk_container_add(GTK_CONTAINER(window), vbox);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 5);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 5);
    gtk_box_pack_start(GTK_BOX(vbox), grid, FALSE, FALSE, 5);

    // Linha 0: Código e Quantidade
    GtkWidget *label_codigo = gtk_label_new("Código:");
    gtk_grid_attach(GTK_GRID(grid), label_codigo, 0, 0, 1, 1);
    pdv_data->entry_codigo = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(pdv_data->entry_codigo), 15);
    gtk_grid_attach(GTK_GRID(grid), pdv_data->entry_codigo, 1, 0, 1, 1);

    GtkWidget *label_qtde = gtk_label_new("Qtd:");
    gtk_grid_attach(GTK_GRID(grid), label_qtde, 2, 0, 1, 1);
    pdv_data->spin_quantidade = gtk_spin_button_new_with_range(1, 999, 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(pdv_data->spin_quantidade), 1);
    gtk_grid_attach(GTK_GRID(grid), pdv_data->spin_quantidade, 3, 0, 1, 1);

    // Linha 1: Botões Adicionar, Finalizar e Nova Venda
    GtkWidget *btn_adicionar = gtk_button_new_with_label("➕ Adicionar");
    // Após criar pdv_data->entry_codigo
g_signal_connect(pdv_data->entry_codigo, "activate", G_CALLBACK(on_adicionar_produto), pdv_data);
    gtk_grid_attach(GTK_GRID(grid), btn_adicionar, 0, 1, 1, 1);

    GtkWidget *btn_finalizar = gtk_button_new_with_label("💳 Finalizar Venda");
    g_signal_connect(btn_finalizar, "clicked", G_CALLBACK(on_finalizar_venda), pdv_data);
    gtk_grid_attach(GTK_GRID(grid), btn_finalizar, 1, 1, 1, 1);

    GtkWidget *btn_nova_venda = gtk_button_new_with_label("🔄 Nova Venda");
    g_signal_connect(btn_nova_venda, "clicked", G_CALLBACK(on_nova_venda), pdv_data);
    gtk_grid_attach(GTK_GRID(grid), btn_nova_venda, 2, 1, 1, 1);

    GtkWidget *btn_admin = gtk_button_new_with_label("⚙️ Administração");
    g_signal_connect(btn_admin, "clicked", G_CALLBACK(on_abrir_admin), NULL);
    gtk_grid_attach(GTK_GRID(grid), btn_admin, 3, 1, 1, 1);

    // Linha 2: Total
    pdv_data->label_total = gtk_label_new("Total: R$ 0.00");
    gtk_grid_attach(GTK_GRID(grid), pdv_data->label_total, 0, 2, 4, 1);

    // Linha 3: Forma de Pagamento
    GtkWidget *label_pgto = gtk_label_new("Pagamento:");
    gtk_grid_attach(GTK_GRID(grid), label_pgto, 0, 3, 1, 1);
    
    pdv_data->combo_pgto = gtk_combo_box_new();
    preencher_combo_pagamento(GTK_COMBO_BOX(pdv_data->combo_pgto));
    gtk_grid_attach(GTK_GRID(grid), pdv_data->combo_pgto, 1, 3, 3, 1);

    // Linha 4: Área de log (TextView com Scroll)
    GtkWidget *scrolled = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_box_pack_start(GTK_BOX(vbox), scrolled, TRUE, TRUE, 5);

    pdv_data->text_view_log = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(pdv_data->text_view_log), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(pdv_data->text_view_log), GTK_WRAP_WORD);
    gtk_container_add(GTK_CONTAINER(scrolled), pdv_data->text_view_log);

    // Mensagem inicial
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(pdv_data->text_view_log));
    GtkTextIter iter;
    gtk_text_buffer_get_end_iter(buffer, &iter);
    gtk_text_buffer_insert(buffer, &iter, "🖥️ NexusFiscal PDV iniciado!\nConecte-se ao servidor local para começar.\n", -1);

    gtk_widget_show_all(window);
    return window;
}