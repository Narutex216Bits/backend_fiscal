#include <gtk/gtk.h>
#include <stdio.h>
#include <string.h>
#include <curl/curl.h>
#include <json-c/json.h>
#include "config.h"
#include "api.h"

// Estrutura para passar dados entre callbacks
typedef struct {
    GtkWidget *entry_ip;
    GtkWidget *btn_testar;
    GtkWidget *image_status;
    GtkWidget *dialog;
    char server_url[256];
} ConfigData;

// Função para testar a conexão com o servidor
void testar_conexao(GtkWidget *widget, gpointer data) {
    ConfigData *cfg = (ConfigData *)data;
    const char *ip = gtk_entry_get_text(GTK_ENTRY(cfg->entry_ip));
    
    // Monta a URL
    char url[256];
    snprintf(url, sizeof(url), "http://%s:8000/health", ip);
    
    // Faz uma requisição GET usando libcurl
    CURL *curl;
    CURLcode res;
    char response[1024] = {0};
    
    curl_global_init(CURL_GLOBAL_DEFAULT);
    curl = curl_easy_init();
    if (curl) {
        curl_easy_setopt(curl, CURLOPT_URL, url);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 3L);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, NULL);
        res = curl_easy_perform(curl);
        
        if (res == CURLE_OK) {
            // Conexão bem-sucedida
            gtk_image_set_from_icon_name(GTK_IMAGE(cfg->image_status), "emblem-ok", GTK_ICON_SIZE_BUTTON);
            gtk_widget_set_tooltip_text(cfg->image_status, "Conectado");
            // Habilita botão de salvar
            gtk_widget_set_sensitive(gtk_dialog_get_widget_for_response(GTK_DIALOG(cfg->dialog), GTK_RESPONSE_OK), TRUE);
        } else {
            // Falha na conexão
            gtk_image_set_from_icon_name(GTK_IMAGE(cfg->image_status), "emblem-important", GTK_ICON_SIZE_BUTTON);
            gtk_widget_set_tooltip_text(cfg->image_status, "Falha na conexão");
            gtk_widget_set_sensitive(gtk_dialog_get_widget_for_response(GTK_DIALOG(cfg->dialog), GTK_RESPONSE_OK), FALSE);
        }
        curl_easy_cleanup(curl);
    }
    curl_global_cleanup();
}

// Função para salvar a configuração em um arquivo INI
void salvar_configuracao(const char *ip) {
    FILE *f = fopen("nexusfiscal.ini", "w");
    if (f) {
        fprintf(f, "[SERVER]\n");
        fprintf(f, "IP=%s\n", ip);
        fclose(f);
    }
}

// Função para carregar a configuração do arquivo INI (se existir)
int carregar_configuracao(char *ip, size_t size) {
    FILE *f = fopen("nexusfiscal.ini", "r");
    if (f) {
        char line[256];
        while (fgets(line, sizeof(line), f)) {
            if (strncmp(line, "IP=", 3) == 0) {
                strncpy(ip, line + 3, size - 1);
                ip[size - 1] = '\0';
                // Remove newline
                char *p = strchr(ip, '\n');
                if (p) *p = '\0';
                fclose(f);
                return 1;
            }
        }
        fclose(f);
    }
    return 0;
}

// Janela de configuração
int exibir_janela_configuracao() {
    GtkWidget *dialog, *content_area, *vbox, *hbox, *label, *entry, *btn_testar, *image;
    GtkWidget *btn_salvar;
    GtkDialogFlags flags = GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT;
    
    dialog = gtk_dialog_new_with_buttons("NexusFiscal - Configuração",
                                         NULL, flags,
                                         "_Salvar", GTK_RESPONSE_OK,
                                         "_Cancelar", GTK_RESPONSE_CANCEL,
                                         NULL);
    
    content_area = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    vbox = gtk_vbox_new(FALSE, 5);
    gtk_container_add(GTK_CONTAINER(content_area), vbox);
    
    // Label
    label = gtk_label_new("Digite o IP do servidor backend:");
    gtk_box_pack_start(GTK_BOX(vbox), label, FALSE, FALSE, 5);
    
    // Campo de IP com botão de teste
    hbox = gtk_hbox_new(FALSE, 5);
    entry = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(entry), 20);
    gtk_box_pack_start(GTK_BOX(hbox), entry, TRUE, TRUE, 5);
    
    btn_testar = gtk_button_new_with_label("Testar");
    gtk_box_pack_start(GTK_BOX(hbox), btn_testar, FALSE, FALSE, 5);
    
    image = gtk_image_new_from_icon_name("emblem-unknown", GTK_ICON_SIZE_BUTTON);
    gtk_box_pack_start(GTK_BOX(hbox), image, FALSE, FALSE, 5);
    
    gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 5);
    
    // Carregar IP salvo, se existir
    char ip_salvo[256] = "";
    if (carregar_configuracao(ip_salvo, sizeof(ip_salvo))) {
        gtk_entry_set_text(GTK_ENTRY(entry), ip_salvo);
        // Testa automaticamente ao carregar
    }
    
    // Estrutura para passar dados
    ConfigData cfg;
    cfg.entry_ip = entry;
    cfg.btn_testar = btn_testar;
    cfg.image_status = image;
    cfg.dialog = dialog;
    
    g_signal_connect(btn_testar, "clicked", G_CALLBACK(testar_conexao), &cfg);
    
    // Ao clicar em salvar, salva o IP e sai
    g_signal_connect(dialog, "response", G_CALLBACK(on_config_response), &cfg);
    
    gtk_widget_show_all(dialog);
    int result = gtk_dialog_run(GTK_DIALOG(dialog));
    
    if (result == GTK_RESPONSE_OK) {
        const char *ip = gtk_entry_get_text(GTK_ENTRY(entry));
        if (strlen(ip) > 0) {
            salvar_configuracao(ip);
            // Atualiza a URL global em config.h? Melhor usar uma variável global
            // Vamos guardar em um arquivo, e no main.c, lemos e definimos SERVER_URL
            // Para simplificar, vamos definir uma variável global char server_ip[256]
            // e atualizar a URL antes de compilar? Melhor: ler o arquivo no main.c
            // e setar a URL dinamicamente.
            // Por enquanto, vamos retornar o IP para o main.c.
            // Vou modificar a função para retornar o IP escolhido.
        }
    }
    gtk_widget_destroy(dialog);
    return result;
}