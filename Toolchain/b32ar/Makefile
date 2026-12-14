# b32ar, the archiver. It shares the object and archive code with the other tools, in ../common.
CC = gcc
CFLAGS = -std=c99 -pedantic -Wall -Wextra -Werror -O2 -I../common
SRC = main.c ../common/util.c ../common/obj.c ../common/archive.c

b32ar: $(SRC) ../common/util.h ../common/obj.h ../common/archive.h
	$(CC) $(CFLAGS) -o $@ $(SRC)

clean:
	rm -f b32ar

.PHONY: clean
