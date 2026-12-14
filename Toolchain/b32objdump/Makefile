# b32objdump, the disassembler. It shares the object code and the instruction set with the
# other tools, in ../common.
CC = gcc
CFLAGS = -std=c99 -pedantic -Wall -Wextra -Werror -O2 -I../common
SRC = main.c decode.c ../common/util.c ../common/obj.c ../common/archive.c ../common/isa.c

b32objdump: $(SRC) decode.h ../common/util.h ../common/obj.h ../common/archive.h ../common/isa.h
	$(CC) $(CFLAGS) -o $@ $(SRC)

clean:
	rm -f b32objdump

.PHONY: clean
