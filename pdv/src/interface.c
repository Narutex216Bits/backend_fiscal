// src/interface.c
#include <gtk/gtk.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "interface.h"
#include "api.h"

#define MAX_ITENS 100

// Estrutura para um item da venda
typedef struct {
    char codigo[20];
    char descricao[100];
    double quantidade;
    double valor_unitario;
} ItemVenda;

// Estrutura principal do PDV
typedef struct {
    GtkWidget *entry_codigo;
    GtkWidget *spin_quantidade;
    GtkWidget *label_total;
    GtkWidget *text_view_log;
    double total_venda;
    int num_itens;
    ItemVenda itens[MAX_ITENS];
} PDVData;

static PDVData *pdv_data;

// Função para adicionar um produto à lista (e atualizar total)
void adicionar_item(PDVData *pdv, const char *codigo, const char *descricao, 
                     double quantidade, double valor_unitario) {
    if (pdv->num_itens >= MAX_ITENS) {
        GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(pdv->text_view_log));
        GtkTextIter iter;
        gtk_text_buffer_get_end_iter(buffer, &iter);
        gtk_text_buffer_insert(buffer, &iter, "❌ Limite de itens por venda atingido!\n", -1);
        return;
    }
    
    // Copia dados
    strncpy(pdv->itens[pdv->num_itens].codigo, codigo, sizeof(pdv->itens[0].codigo)-1);
    strncpy(pdv->itens[pdv->num_itens].descricao, descricao, sizeof(pdv->itens[0].descricao)-1);
    pdv->itens[pdv->num_itens].quantidade = quantidade;
    pdv->itens[pdv->num_itens].valor_unitario = valor_unitario;
    pdv->num_itens++;
    
    // Atualiza total
    pdv->total_venda += quantidade * valor_unitario;
    char total_str[50];
    snprintf(total_str, sizeof(total_str), "Total: R$ %.2f", pdv->total_venda);
    gtk_label_set_text(GTK_LABEL(pdv->label_total), total_str);
}

// Callback para adicionar produto (busca na API ou simula)
void on_adicionar_produto(GtkWidget *widget, gpointer data) {
    PDVData *pdv = (PDVData *)data;
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(pdv->text_view_log));
    GtkTextIter iter;
    gtk_text_buffer_get_end_iter(buffer, &iter);

    const char *codigo = gtk_entry_get_text(GTK_ENTRY(pdv->entry_codigo));
    double quantidade = gtk_spin_button_get_value(GTK_SPIN_BUTTON(pdv->spin_quantidade));

    // TODO: Buscar produto na API usando api_buscar_produto(codigo)
    // Por enquanto, simula com dados fixos (apenas para teste)
    char descricao[100];
    double preco = 0;
    
    if (strcmp(codigo, "001") == 0) {
        strcpy(descricao, "Arroz 5kg");
        preco = 25.90;
    } else if (strcmp(codigo, "002") == 0) {
        strcpy(descricao, "Feijão 1kg");
        preco = 8.50;
    } else if (strcmp(codigo, "003") == 0) {
        strcpy(descricao, "Açúcar 1kg");
        preco = 4.75;
    } else if (strcmp(codigo, "004") == 0) {
        strcpy(descricao, "Café 500g");
        preco = 12.90;
    } else {
        // Produto não encontrado
        gtk_text_buffer_insert(buffer, &iter, "❌ Produto não encontrado!\n", -1);
        return;
    }
    
    // Adiciona à lista
    adicionar_item(pdv, codigo, descricao, quantidade, preco);
    
    // Log
    char msg[256];
    snprintf(msg, sizeof(msg), "🔹 Adicionado: %s x %.2f (R$ %.2f cada)\n", descricao, quantidade, preco);
    gtk_text_buffer_insert(buffer, &iter, msg, -1);
    
    // Limpa campo código para próxima leitura
    gtk_entry_set_text(GTK_ENTRY(pdv->entry_codigo), "");
    gtk_widget_grab_focus(pdv->entry_codigo);
}

// Callback para finalizar venda (envia para o backend)
void on_finalizar_venda(GtkWidget *widget, gpointer data) {
    PDVData *pdv = (PDVData *)data;
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(pdv->text_view_log));
    GtkTextIter iter;
    gtk_text_buffer_get_end_iter(buffer, &iter);

    if (pdv->num_itens == 0) {
        gtk_text_buffer_insert(buffer, &iter, "⚠️ Nenhum produto adicionado!\n", -1);
        return;
    }

    // 1. Monta o JSON dinamicamente com todos os itens
    // Tamanho máximo estimado: 100 itens * 150 bytes ~ 15KB, seguro.
    char json[16384];
    char *ptr = json;
    ptr += sprintf(ptr, "{");
    ptr += sprintf(ptr, "\"pdv_id\": \"PDV-C-TESTE\",");
    ptr += sprintf(ptr, "\"numero_caixa\": 1,");
    ptr += sprintf(ptr, "\"cliente_cpf\": \"12345678909\",");
    ptr += sprintf(ptr, "\"forma_pagamento\": \"Dinheiro\",");
    ptr += sprintf(ptr, "\"produtos\": [");
    
    for (int i = 0; i < pdv->num_itens; i++) {
        if (i > 0) ptr += sprintf(ptr, ",");
        ptr += sprintf(ptr, "{");
        ptr += sprintf(ptr, "\"codigo\": \"%s\",", pdv->itens[i].codigo);
        ptr += sprintf(ptr, "\"descricao\": \"%s\",", pdv->itens[i].descricao);
        ptr += sprintf(ptr, "\"quantidade\": %.2f,", pdv->itens[i].quantidade);
        ptr += sprintf(ptr, "\"valor_unitario\": %.2f", pdv->itens[i].valor_unitario);
        ptr += sprintf(ptr, "}");
    }
    ptr += sprintf(ptr, "]");
    ptr += sprintf(ptr, "}");

    // 2. Envia para o backend
    gtk_text_buffer_insert(buffer, &iter, "⏳ Enviando venda para o servidor...\n", -1);
    
    char *resposta = api_emitir_nota(json, NULL); // NULL = sem token (por enquanto)
    
    // 3. Exibe a resposta no log
    gtk_text_buffer_insert(buffer, &iter, "📥 Resposta do servidor:\n", -1);
    gtk_text_buffer_insert(buffer, &iter, resposta, -1);
    gtk_text_buffer_insert(buffer, &iter, "\n", -1);
    
    free(resposta);
    
    // 4. Limpa a venda (reseta lista e total)
    pdv->num_itens = 0;
    pdv->total_venda = 0;
    gtk_label_set_text(GTK_LABEL(pdv->label_total), "Total: R$ 0.00");
    
    // Log
    gtk_text_buffer_insert(buffer, &iter, "🔄 Venda finalizada. Pronto para nova venda.\n", -1);
}

// Função para criar a janela principal
GtkWidget* criar_janela_principal() {
    pdv_data = g_malloc0(sizeof(PDVData));
    pdv_data->num_itens = 0;
    pdv_data->total_venda = 0;

    GtkWidget *window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window), "NexusFiscal - PDV");
    gtk_window_set_default_size(GTK_WINDOW(window), 700, 500);
    gtk_window_set_position(GTK_WINDOW(window), GTK_WIN_POS_CENTER);
    g_signal_connect(window, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    // Container principal
    GtkWidget *vbox = gtk_vbox_new(FALSE, 5);
    gtk_container_add(GTK_CONTAINER(window), vbox);

    // Grid para entrada de dados
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 5);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 5);
    gtk_box_pack_start(GTK_BOX(vbox), grid, FALSE, FALSE, 5);

    // Código do produto
    GtkWidget *label_codigo = gtk_label_new("Código:");
    gtk_grid_attach(GTK_GRID(grid), label_codigo, 0, 0, 1, 1);
    pdv_data->entry_codigo = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(pdv_data->entry_codigo), 15);
    gtk_grid_attach(GTK_GRID(grid), pdv_data->entry_codigo, 1, 0, 1, 1);

    // Quantidade
    GtkWidget *label_qtde = gtk_label_new("Qtd:");
    gtk_grid_attach(GTK_GRID(grid), label_qtde, 2, 0, 1, 1);
    pdv_data->spin_quantidade = gtk_spin_button_new_with_range(0.01, 999, 0.1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(pdv_data->spin_quantidade), 1);
    gtk_grid_attach(GTK_GRID(grid), pdv_data->spin_quantidade, 3, 0, 1, 1);

    // Botões
    GtkWidget *btn_adicionar = gtk_button_new_with_label("➕ Adicionar");
    g_signal_connect(btn_adicionar, "clicked", G_CALLBACK(on_adicionar_produto), pdv_data);
    gtk_grid_attach(GTK_GRID(grid), btn_adicionar, 0, 1, 2, 1);

    GtkWidget *btn_finalizar = gtk_button_new_with_label("💳 Finalizar Venda");
    g_signal_connect(btn_finalizar, "clicked", G_CALLBACK(on_finalizar_venda), pdv_data);
    gtk_grid_attach(GTK_GRID(grid), btn_finalizar, 2, 1, 2, 1);

    // Label do total
    pdv_data->label_total = gtk_label_new("Total: R$ 0.00");
    gtk_grid_attach(GTK_GRID(grid), pdv_data->label_total, 0, 2, 4, 1);

    // Área de log
    GtkWidget *scrolled = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_box_pack_start(GTK_BOX(vbox), scrolled, TRUE, TRUE, 5);

    pdv_data->text_view_log = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(pdv_data->text_view_log), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(pdv_data->text_view_log), GTK_WRAP_WORD);
    gtk_container_add(GTK_CONTAINER(scrolled), pdv_data->text_view_log);

    // Mensagem de boas-vindas
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(pdv_data->text_view_log));
    GtkTextIter iter;
    gtk_text_buffer_get_end_iter(buffer, &iter);
    gtk_text_buffer_insert(buffer, &iter, "🖥️ NexusFiscal PDV iniciado!\nConecte-se ao servidor local para começar.\n", -1);

    gtk_widget_show_all(window);
    return window;
}