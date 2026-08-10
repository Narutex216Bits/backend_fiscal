#include <gtk/gtk.h>
#include "interface.h"

int main(int argc, char *argv[]) {
    gtk_init(&argc, &argv);

    // Cria a janela principal
    GtkWidget *window = criar_janela_principal();

    // Entra no loop principal do GTK
    gtk_main();

    return 0;
}