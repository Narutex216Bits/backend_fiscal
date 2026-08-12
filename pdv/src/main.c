// src/main.c
#include <gtk/gtk.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "interface.h"   // <-- ESSENCIAL
#include "api.h"
#include "config.h"

// ... resto do código (mantenha igual)

// Variável global para a URL do servidor (dinâmica)
char g_server_url[512] = "http://localhost:8000";

// Função para carregar configuração
void carregar_url_do_arquivo() {
    FILE *f = fopen("nexusfiscal.ini", "r");
    if (f) {
        char line[256];
        while (fgets(line, sizeof(line), f)) {
            if (strncmp(line, "IP=", 3) == 0) {
                char ip[256];
                strncpy(ip, line + 3, sizeof(ip) - 1);
                ip[sizeof(ip) - 1] = '\0';
                char *p = strchr(ip, '\n');
                if (p) *p = '\0';
                snprintf(g_server_url, sizeof(g_server_url), "http://%s:8000", ip);
                break;
            }
        }
        fclose(f);
    }
}

// Função para exibir a janela de configuração e obter o IP
int exibir_janela_configuracao(char *server_url, size_t size) {
    GtkWidget *dialog, *content_area, *vbox, *hbox, *label, *entry, *btn_testar;
    GtkWidget *image_status;
    int result = GTK_RESPONSE_CANCEL;
    
    dialog = gtk_dialog_new_with_buttons("NexusFiscal - Configuração",
                                         NULL, GTK_DIALOG_MODAL,
                                         "_Salvar", GTK_RESPONSE_OK,
                                         "_Cancelar", GTK_RESPONSE_CANCEL,
                                         NULL);
    
    content_area = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    
    // Substituído gtk_vbox_new por gtk_box_new
    vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    gtk_container_add(GTK_CONTAINER(content_area), vbox);
    
    label = gtk_label_new("Digite o IP do servidor backend:");
    gtk_box_pack_start(GTK_BOX(vbox), label, FALSE, FALSE, 5);
    
    // Substituído gtk_hbox_new por gtk_box_new
    hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5);
    entry = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(entry), 20);
    gtk_box_pack_start(GTK_BOX(hbox), entry, TRUE, TRUE, 5);
    
    btn_testar = gtk_button_new_with_label("Testar");
    gtk_box_pack_start(GTK_BOX(hbox), btn_testar, FALSE, FALSE, 5);
    
    image_status = gtk_image_new_from_icon_name("emblem-unknown", GTK_ICON_SIZE_BUTTON);
    gtk_box_pack_start(GTK_BOX(hbox), image_status, FALSE, FALSE, 5);
    gtk_box_pack_start(GTK_BOX(vbox), hbox, FALSE, FALSE, 5);
    
    gtk_widget_show_all(dialog);
    
    gint resp = gtk_dialog_run(GTK_DIALOG(dialog));
    if (resp == GTK_RESPONSE_OK) {
        const char *ip = gtk_entry_get_text(GTK_ENTRY(entry));
        if (strlen(ip) > 0) {
            snprintf(server_url, size, "http://%s:8000", ip);
            result = GTK_RESPONSE_OK;
        }
    }
    gtk_widget_destroy(dialog);
    return result;
}

int main(int argc, char *argv[]) {
    gtk_init(&argc, &argv);

    // 1. Carrega configuração do arquivo (se existir)
    carregar_url_do_arquivo();

    // 2. Se não houver configuração ou a URL for inválida, exibe janela
    if (strcmp(g_server_url, "http://localhost:8000") == 0) {
        char nova_url[512] = "";
        int resp = exibir_janela_configuracao(nova_url, sizeof(nova_url));
        if (resp == GTK_RESPONSE_OK) {
            strncpy(g_server_url, nova_url, sizeof(g_server_url) - 1);
            g_server_url[sizeof(g_server_url) - 1] = '\0';
        } else {
            // Usuário cancelou, sai do programa
            return 1;
        }
    }

    // 3. Atualiza a URL no módulo de API
    set_server_url(g_server_url);

    // 4. Cria a janela principal do PDV
    GtkWidget *window = criar_janela_principal();

    // 5. Entra no loop principal do GTK
    gtk_main();

    return 0;
}