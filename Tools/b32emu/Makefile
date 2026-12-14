# b32emu, the fast B32P4 emulator.
CC = gcc
CFLAGS = -std=c99 -pedantic -O3 -Wall -Wextra -Werror

b32emu: main.c cpu.c cycles.c devices.c cpu.h cycles.h devices.h
	$(CC) $(CFLAGS) -o $@ main.c cpu.c cycles.c devices.c

clean:
	rm -f b32emu

.PHONY: clean
