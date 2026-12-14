# libc: the start code (crt0.o), the C library (libc.a) and the runtime (librt.a), built
# into build/ with the tools of the folders beside it. The objects depend on the tools and
# the headers too, so a changed compiler rebuilds all of libc.
AS := ../b32as/b32as
CC := ../b32cc/b32cc
AR := ../b32ar/b32ar
B := build

RT_SRC := $(wildcard rt/*.c)
LIB_SRC := $(wildcard *.c)
HDRS := $(wildcard include/*.h include/sys/*.h)

all: $(B)/crt0.o $(B)/libc.a $(B)/librt.a

$(B)/crt0.o: crt0.asm $(AS) | $(B)
	$(AS) -c crt0.asm $@

$(B)/%.o: %.c $(CC) $(AS) $(HDRS) | $(B)
	$(CC) -I include -D__B32P4__ $< -o $(B)/$*.asm
	$(AS) -c $(B)/$*.asm $@
	rm -f $(B)/$*.asm

$(B)/librt.a: $(RT_SRC:%.c=$(B)/%.o)
	rm -f $@
	$(AR) rcs $@ $^

$(B)/libc.a: $(LIB_SRC:%.c=$(B)/%.o)
	rm -f $@
	$(AR) rcs $@ $^

$(B):
	mkdir -p $(B)/rt

clean:
	rm -rf $(B)

.PHONY: all clean
