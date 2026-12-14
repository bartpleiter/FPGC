# b32ar, the archiver. It shares the object file code with b32as.
CC = gcc
CFLAGS = -std=c99 -pedantic -Wall -Wextra -Werror -O2 -I../b32as
SRC = main.c write.c read.c ../b32as/obj.c

b32ar: $(SRC) archive.h ../b32as/obj.h
	$(CC) $(CFLAGS) -o $@ $(SRC)

clean:
	rm -f b32ar

.PHONY: clean
