# b32as, the assembler.
CC = gcc
CFLAGS = -std=c99 -pedantic -Wall -Wextra -Werror -O2
SRC = main.c lexer.c place.c encode.c symtab.c util.c obj.c mnem.c

b32as: $(SRC) asm.h obj.h mnem.h
	$(CC) $(CFLAGS) -o $@ $(SRC)

clean:
	rm -f b32as

.PHONY: clean
