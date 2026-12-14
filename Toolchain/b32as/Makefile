# b32as, the assembler. isa.c and obj.c are shared with the other tools.
CC = gcc
CFLAGS = -std=c99 -pedantic -Wall -Wextra -Werror -O2
SRC = main.c parse.c encode.c symbols.c isa.c obj.c

b32as: $(SRC) asm.h isa.h obj.h
	$(CC) $(CFLAGS) -o $@ $(SRC)

clean:
	rm -f b32as

.PHONY: clean
