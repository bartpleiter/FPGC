# b32as

The assembler for B32P4, the CPU of the [FPGC](https://fpgc.bartpleiter.com), in C. It reads the [assembly language](https://fpgc.bartpleiter.com/toolchain/assembly/) and writes a binary image, or with `-c` an object file for [b32ld](../b32ld).

```bash
Toolchain/b32as/b32as program.asm program.bin
Toolchain/b32as/b32as boot.asm boot.bin --base 0x04000000
Toolchain/b32as/b32as -c program.asm program.o
```

For objects, the language has sections and global labels:

```text
.text main    ; a section of code named main; .rodata, .data and .bss for constants, data and zeroed data
.global main  ; a label that other objects can use
.zero 16      ; 16 zero words
.dw Table+8   ; a label's address plus a number of bytes, also in addr2reg
```

In an image, the sections follow each other from the base address: first the text sections, then rodata, data and bss.
