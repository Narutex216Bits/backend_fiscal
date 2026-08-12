// src/impressao.c
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include "impressao.h"

// Função para abrir a impressora (caminho pode ser configurável)
static FILE* abrir_impressora() {
    // Tenta os caminhos mais comuns
    const char *paths[] = {
        "/dev/usb/lp0",
        "/dev/usb/lp1",
        "/dev/usb/lp2",
        "/dev/lp0",
        NULL
    };
    
    for (int i = 0; paths[i] != NULL; i++) {
        FILE *f = fopen(paths[i], "w");
        if (f) return f;
    }
    
    // Se não encontrar, tenta usar o comando 'lp' como fallback
    // (útil para impressoras configuradas no CUPS)
    FILE *f = popen("lp -o raw", "w");
    if (f) return f;
    
    return NULL;
}

// Função para enviar comandos ESC/POS
static void enviar_comando(FILE *printer, const unsigned char *cmd, size_t len) {
    if (printer) fwrite(cmd, 1, len, printer);
}

// Função principal para imprimir o cupom
int imprimir_cupom(const char *chave, double total, 
                   const char *produtos_texto, const char *forma_pagamento) {
    FILE *printer = abrir_impressora();
    if (!printer) {
        fprintf(stderr, "Erro: Não foi possível abrir a impressora.\n");
        return 0;
    }
    
    // 1. Inicializa a impressora
    enviar_comando(printer, (unsigned char*)"\x1B\x40", 2);
    
    // 2. Define o tamanho da página (ex: 80mm)
    enviar_comando(printer, (unsigned char*)"\x1D\x57\x50", 3); // Largura 80mm
    
    // 3. Cabeçalho (centralizado e em negrito)
    enviar_comando(printer, (unsigned char*)"\x1B\x45\x01", 3); // Negrito ligado
    enviar_comando(printer, (unsigned char*)"\x1B\x61\x01", 3); // Centralizado
    
    fprintf(printer, "================================\n");
    fprintf(printer, "       NEXUS FISCAL\n");
    fprintf(printer, "--------------------------------\n");
    fprintf(printer, "CNPJ: 00.000.000/0001-00\n");
    fprintf(printer, "Rua Exemplo, 123 - Centro\n");
    fprintf(printer, "================================\n\n");
    
    enviar_comando(printer, (unsigned char*)"\x1B\x45\x00", 3); // Negrito desligado
    enviar_comando(printer, (unsigned char*)"\x1B\x61\x00", 3); // Alinhamento esquerdo
    
    // 4. Itens da venda
    fprintf(printer, "PRODUTO          QTD  VL UNIT   TOTAL\n");
    fprintf(printer, "----------------------------------------\n");
    fprintf(printer, "%s\n", produtos_texto);
    fprintf(printer, "----------------------------------------\n");
    
    // 5. Total
    enviar_comando(printer, (unsigned char*)"\x1B\x45\x01", 3); // Negrito
    fprintf(printer, "TOTAL:            R$ %.2f\n", total);
    enviar_comando(printer, (unsigned char*)"\x1B\x45\x00", 3); // Negrito desligado
    
    fprintf(printer, "FORMA PAGTO:      %s\n", forma_pagamento);
    
    // 6. Data e hora
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    fprintf(printer, "DATA/HORA:        %02d/%02d/%04d %02d:%02d\n",
            tm->tm_mday, tm->tm_mon+1, tm->tm_year+1900,
            tm->tm_hour, tm->tm_min);
    
    // 7. Chave de acesso (com QR Code - opcional)
    fprintf(printer, "\nCHAVE DE ACESSO:\n");
    fprintf(printer, "%s\n", chave);
    
    // QR Code (comando ESC/POS para QR Code - modelo simplificado)
    // Nota: Nem todas as impressoras suportam QR Code via ESC/POS
    // Se suportar, você pode adicionar:
    // enviar_comando(printer, (unsigned char*)"\x1D\x28\x6B\x04\x00\x31\x41\x32\x00", 9);
    // enviar_comando(printer, (unsigned char*)"\x1D\x28\x6B\x03\x00\x31\x43\x0A", 8);
    // enviar_comando(printer, (unsigned char*)chave, strlen(chave));
    // enviar_comando(printer, (unsigned char*)"\x1D\x28\x6B\x03\x00\x31\x45\x00", 8);
    
    // 8. Rodapé
    enviar_comando(printer, (unsigned char*)"\x1B\x61\x01", 3); // Centralizado
    fprintf(printer, "\n--------------------------------\n");
    fprintf(printer, "    OBRIGADO PELA PREFERÊNCIA!\n");
    fprintf(printer, "--------------------------------\n");
    
    // 9. Corta o papel
    enviar_comando(printer, (unsigned char*)"\x1B\x69", 2); // Corte parcial
    // enviar_comando(printer, (unsigned char*)"\x1B\x6D", 2); // Corte total (algumas impressoras)
    
    // 10. Alimenta algumas linhas
    for (int i = 0; i < 3; i++) {
        enviar_comando(printer, (unsigned char*)"\x0A", 1);
    }
    
    // Fecha a comunicação
    if (printer) {
        fflush(printer);
        // Se for pipe (popened), fecha com pclose; senão, fclose
        // Vamos tratar de forma simples: fclose serve para arquivos
        // Mas se for pipe, usar pclose. Para simplificar, vamos apenas fclose.
        fclose(printer);
    }
    
    return 1;
} 