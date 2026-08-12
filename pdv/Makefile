CC = gcc
CFLAGS = -Wall -Wextra -O2 -Iinclude `pkg-config --cflags gtk+-3.0 libcurl json-c`
LIBS = `pkg-config --libs gtk+-3.0 libcurl json-c` -lcurl -ljson-c

SRC_DIR = src
SRC = $(SRC_DIR)/main.c $(SRC_DIR)/interface.c $(SRC_DIR)/api.c $(SRC_DIR)/impressao.c $(SRC_DIR)/admin.c $(SRC_DIR)/configuracao.c
OBJ = $(SRC:.c=.o)
TARGET = nexusfiscal-pdv

GLADE_FILE = interface/main.glade
GLADE_TARGET = main.glade

all: $(TARGET) copy_glade

$(TARGET): $(OBJ)
	$(CC) -o $@ $^ $(LIBS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

copy_glade:
	cp $(GLADE_FILE) $(GLADE_TARGET)

clean:
	rm -f $(OBJ) $(TARGET) $(GLADE_TARGET)

run: $(TARGET) copy_glade
	./$(TARGET)

.PHONY: all clean run copy_glade