# b32as

The assembler for B32P4, the CPU of the [FPGC](https://fpgc.bartpleiter.com), in C. It reads [b32asm](../b32asm)'s language and gives the same bytes. With `-c`, it writes an object file for [b32ld](../b32ld) instead of an image.

```bash
Toolchain/b32as/b32as program.asm program.bin
Toolchain/b32as/b32as boot.asm boot.bin --base 0x04000000
Toolchain/b32as/b32as -c program.asm program.o
```

Besides b32asm's language, an object file has sections and symbols:

```text
.text         ; code; .rodata, .data and .bss for constants, data and zeroed data
.global Name  ; a label other objects can use
.zero 16      ; 16 bytes of zeros
```
