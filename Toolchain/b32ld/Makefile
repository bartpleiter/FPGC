# b32ld, the linker. It shares the object file code with b32as, and the archive reader
# with b32ar.
CC = gcc
CFLAGS = -std=c99 -pedantic -Wall -Wextra -Werror -O2 -I../b32as
SRC = main.c link.c ../b32ar/read.c ../b32as/obj.c

b32ld: $(SRC) link.h ../b32ar/archive.h ../b32as/obj.h
	$(CC) $(CFLAGS) -o $@ $(SRC)

clean:
	rm -f b32ld

.PHONY: clean
