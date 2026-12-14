# b32objdump, the disassembler. It shares the object file code and the mnemonics with
# b32as.
CC = gcc
CFLAGS = -std=c99 -pedantic -Wall -Wextra -Werror -O2 -I../b32as
SRC = main.c decode.c ../b32as/obj.c ../b32as/mnem.c

b32objdump: $(SRC) decode.h ../b32as/obj.h ../b32as/mnem.h
	$(CC) $(CFLAGS) -o $@ $(SRC)

clean:
	rm -f b32objdump

.PHONY: clean
