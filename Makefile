# Makefile do compilador FMSL (fmc)
CC      ?= gcc
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra -Wpedantic -D_POSIX_C_SOURCE=200809L
SRC     := $(wildcard src/*.c)
OBJ     := $(SRC:src/%.c=build/obj/%.o)
BIN     := build/fmc

RUNTIME_SRC := $(wildcard runtime-java/src/br/pucgo/fm/runtime/*.java runtime-java/src/br/pucgo/fm/sim/*.java)

.PHONY: all clean testes jvm-exemplo

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $^

build/obj/%.o: src/%.c $(wildcard src/*.h)
	@mkdir -p build/obj
	$(CC) $(CFLAGS) -c -o $@ $<

testes: $(BIN)
	./testes/executar_testes.sh

# Traduz o exemplo principal para Java e executa na JVM com o simulador
jvm-exemplo: $(BIN)
	./scripts/fm-jvm.sh exemplos/validos/boas_vindas.fm exemplos/cenarios/boas_vindas.cen

clean:
	rm -rf build
