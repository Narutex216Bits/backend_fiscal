# ======================================================
# Makefile para o PDV NexusFiscal
# Compilação com GTK3, libcurl e json-c
# ======================================================

CC = gcc
CFLAGS = -Wall -Wextra -O2 -Iinclude `pkg-config --cflags gtk+-3.0 libcurl json-c`
LIBS = `pkg-config --libs gtk+-3.0 libcurl json-c` -lcurl -ljson-c

# Arquivos fonte (ADICIONEI impressao.c)
SRC_DIR = src
SRC = $(SRC_DIR)/main.c $(SRC_DIR)/interface.c $(SRC_DIR)/api.c $(SRC_DIR)/impressao.c $(SRC_DIR)/admin.c
OBJ = $(SRC:.c=.o)

# Nome do executável
TARGET = nexusfiscal-pdv

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) -o $@ $^ $(LIBS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ) $(TARGET)

run: $(TARGET)
	./$(TARGET)

info:
	@echo "🔧 Configuração atual:"
	@echo "  CC     = $(CC)"
	@echo "  CFLAGS = $(CFLAGS)"
	@echo "  LIBS   = $(LIBS)"
	@echo "  TARGET = $(TARGET)"

.PHONY: all clean run info