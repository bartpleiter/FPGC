# b32cc, the C compiler.
CC = gcc
CFLAGS = -std=c99 -pedantic -O2 -g -Wall -Wextra

b32cc: $(wildcard *.c) $(wildcard *.h)
	$(CC) $(CFLAGS) -o $@ $(wildcard *.c)

clean:
	rm -f b32cc

.PHONY: clean
