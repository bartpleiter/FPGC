# b32as, the assembler. It shares the object code and the instruction set with the other
# tools, in ../common.
CC = gcc
CFLAGS = -std=c99 -pedantic -Wall -Wextra -Werror -O2 -I../common
SRC = main.c parse.c encode.c symbols.c ../common/util.c ../common/isa.c ../common/obj.c

b32as: $(SRC) asm.h ../common/util.h ../common/isa.h ../common/obj.h
	$(CC) $(CFLAGS) -o $@ $(SRC)

clean:
	rm -f b32as

.PHONY: clean
