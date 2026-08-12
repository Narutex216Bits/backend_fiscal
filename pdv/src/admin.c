// src/admin.c
#include <gtk/gtk.h>
#include <string.h>
#include <stdlib.h>
#include <json-c/json.h>
#include "admin.h"
#include "api.h"

// Estrutura para os campos da janela de administração
typedef struct {
    GtkWidget *entry_cnpj;
    GtkWidget *entry_razao;
    GtkWidget *entry_fantasia;
    GtkWidget *entry_ie;
    GtkWidget *entry_logradouro;
    GtkWidget *entry_numero;
    GtkWidget *entry_bairro;
    GtkWidget *entry_cidade;
    GtkWidget *entry_uf;
    GtkWidget *entry_cep;
    GtkWidget *entry_telefone;
    GtkWidget *entry_certificado;
    GtkWidget *entry_senha_cert;
    GtkWidget *text_view_log;
} AdminData;

// Callback para salvar configurações
void on_salvar_configuracoes(GtkWidget *widget, gpointer data) {
    AdminData *admin = (AdminData *)data;
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(admin->text_view_log));
    GtkTextIter iter;
    gtk_text_buffer_get_end_iter(buffer, &iter);

    // 1. Monta JSON com os dados do formulário
    struct json_object *root = json_object_new_object();
    json_object_object_add(root, "cnpj", json_object_new_string(gtk_entry_get_text(GTK_ENTRY(admin->entry_cnpj))));
    json_object_object_add(root, "razao_social", json_object_new_string(gtk_entry_get_text(GTK_ENTRY(admin->entry_razao))));
    json_object_object_add(root, "nome_fantasia", json_object_new_string(gtk_entry_get_text(GTK_ENTRY(admin->entry_fantasia))));
    json_object_object_add(root, "inscricao_estadual", json_object_new_string(gtk_entry_get_text(GTK_ENTRY(admin->entry_ie))));
    json_object_object_add(root, "logradouro", json_object_new_string(gtk_entry_get_text(GTK_ENTRY(admin->entry_logradouro))));
    json_object_object_add(root, "numero", json_object_new_string(gtk_entry_get_text(GTK_ENTRY(admin->entry_numero))));
    json_object_object_add(root, "bairro", json_object_new_string(gtk_entry_get_text(GTK_ENTRY(admin->entry_bairro))));
    json_object_object_add(root, "cidade", json_object_new_string(gtk_entry_get_text(GTK_ENTRY(admin->entry_cidade))));
    json_object_object_add(root, "uf", json_object_new_string(gtk_entry_get_text(GTK_ENTRY(admin->entry_uf))));
    json_object_object_add(root, "cep", json_object_new_string(gtk_entry_get_text(GTK_ENTRY(admin->entry_cep))));
    json_object_object_add(root, "telefone", json_object_new_string(gtk_entry_get_text(GTK_ENTRY(admin->entry_telefone))));
    json_object_object_add(root, "certificado_path", json_object_new_string(gtk_entry_get_text(GTK_ENTRY(admin->entry_certificado))));
    json_object_object_add(root, "certificado_senha", json_object_new_string(gtk_entry_get_text(GTK_ENTRY(admin->entry_senha_cert))));

    const char *json_str = json_object_to_json_string(root);

    // 2. Envia para o backend
    gtk_text_buffer_insert(buffer, &iter, "⏳ Salvando configurações...\n", -1);
    char *resposta = api_salvar_configuracoes(json_str);
    gtk_text_buffer_insert(buffer, &iter, "📥 Resposta:\n", -1);
    gtk_text_buffer_insert(buffer, &iter, resposta, -1);
    gtk_text_buffer_insert(buffer, &iter, "\n", -1);
    free(resposta);

    json_object_put(root);
}

// Função para carregar configurações do backend
void carregar_configuracoes(AdminData *admin) {
    char *resposta = api_obter_configuracoes();
    if (!resposta) {
        GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(admin->text_view_log));
        GtkTextIter iter;
        gtk_text_buffer_get_end_iter(buffer, &iter);
        gtk_text_buffer_insert(buffer, &iter, "❌ Erro ao carregar configurações!\n", -1);
        return;
    }

    struct json_object *parsed = json_tokener_parse(resposta);
    if (parsed) {
        // Preenche os campos
        #define SET_TEXT(entry, key) \
            do { \
                struct json_object *obj; \
                if (json_object_object_get_ex(parsed, key, &obj)) { \
                    gtk_entry_set_text(GTK_ENTRY(entry), json_object_get_string(obj)); \
                } \
            } while(0)
        
        SET_TEXT(admin->entry_cnpj, "cnpj");
        SET_TEXT(admin->entry_razao, "razao_social");
        SET_TEXT(admin->entry_fantasia, "nome_fantasia");
        SET_TEXT(admin->entry_ie, "inscricao_estadual");
        SET_TEXT(admin->entry_logradouro, "logradouro");
        SET_TEXT(admin->entry_numero, "numero");
        SET_TEXT(admin->entry_bairro, "bairro");
        SET_TEXT(admin->entry_cidade, "cidade");
        SET_TEXT(admin->entry_uf, "uf");
        SET_TEXT(admin->entry_cep, "cep");
        SET_TEXT(admin->entry_telefone, "telefone");
        SET_TEXT(admin->entry_certificado, "certificado_path");
        SET_TEXT(admin->entry_senha_cert, "certificado_senha");
        
        json_object_put(parsed);
    }
    free(resposta);
}

// Cria a janela de administração
GtkWidget* criar_janela_admin() {
    AdminData *admin = g_malloc0(sizeof(AdminData));

    GtkWidget *window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window), "NexusFiscal - Administração");
    gtk_window_set_default_size(GTK_WINDOW(window), 600, 700);
    gtk_window_set_position(GTK_WINDOW(window), GTK_WIN_POS_CENTER);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    gtk_container_add(GTK_CONTAINER(window), vbox);

    // Grid para os campos
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_box_pack_start(GTK_BOX(vbox), grid, FALSE, FALSE, 10);

    // Adiciona os campos (label + entry)
    struct Campo {
        const char *label;
        GtkWidget **entry;
    };
    
    struct Campo campos[] = {
        {"CNPJ:", (GtkWidget**)&admin->entry_cnpj},
        {"Razão Social:", (GtkWidget**)&admin->entry_razao},
        {"Nome Fantasia:", (GtkWidget**)&admin->entry_fantasia},
        {"Inscrição Estadual:", (GtkWidget**)&admin->entry_ie},
        {"Logradouro:", (GtkWidget**)&admin->entry_logradouro},
        {"Número:", (GtkWidget**)&admin->entry_numero},
        {"Bairro:", (GtkWidget**)&admin->entry_bairro},
        {"Cidade:", (GtkWidget**)&admin->entry_cidade},
        {"UF:", (GtkWidget**)&admin->entry_uf},
        {"CEP:", (GtkWidget**)&admin->entry_cep},
        {"Telefone:", (GtkWidget**)&admin->entry_telefone},
        {"Certificado (caminho):", (GtkWidget**)&admin->entry_certificado},
        {"Senha do Certificado:", (GtkWidget**)&admin->entry_senha_cert},
    };

    for (int i = 0; i < G_N_ELEMENTS(campos); i++) {
        GtkWidget *label = gtk_label_new(campos[i].label);
        gtk_label_set_xalign(GTK_LABEL(label), 0);
        gtk_grid_attach(GTK_GRID(grid), label, 0, i, 1, 1);
        
        *campos[i].entry = gtk_entry_new();
        gtk_entry_set_width_chars(GTK_ENTRY(*campos[i].entry), 30);
        gtk_grid_attach(GTK_GRID(grid), *campos[i].entry, 1, i, 1, 1);
    }

    // Botão Salvar
    GtkWidget *btn_salvar = gtk_button_new_with_label("💾 Salvar Configurações");
    g_signal_connect(btn_salvar, "clicked", G_CALLBACK(on_salvar_configuracoes), admin);
    gtk_grid_attach(GTK_GRID(grid), btn_salvar, 0, G_N_ELEMENTS(campos), 2, 1);

    // Área de log
    GtkWidget *scrolled = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_box_pack_start(GTK_BOX(vbox), scrolled, TRUE, TRUE, 5);

    admin->text_view_log = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(admin->text_view_log), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(admin->text_view_log), GTK_WRAP_WORD);
    gtk_container_add(GTK_CONTAINER(scrolled), admin->text_view_log);

    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(admin->text_view_log));
    GtkTextIter iter;
    gtk_text_buffer_get_end_iter(buffer, &iter);
    gtk_text_buffer_insert(buffer, &iter, "⚙️ Janela de Administração\nCarregando configurações atuais...\n", -1);

    // Carrega configurações
    carregar_configuracoes(admin);

    gtk_widget_show_all(window);
    return window;
}