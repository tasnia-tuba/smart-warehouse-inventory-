CC      = gcc
CFLAGS  = -Wall -Wextra -std=c99 -pedantic -Iinclude
SRC     = src/main.c src/date.c src/utils.c src/product.c src/inventory.c src/analytics.c src/storage.c

ifeq ($(OS),Windows_NT)
    TARGET = warehouse.exe
else
    TARGET = warehouse
endif

all: $(TARGET)

$(TARGET): $(SRC) include/warehouse.h
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f warehouse warehouse.exe

.PHONY: all run clean
