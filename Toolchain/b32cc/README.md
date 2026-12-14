# b32cc

The C compiler for B32P4, the CPU of the [FPGC](https://fpgc.bartpleiter.com). It compiles C99 (without `_Complex`) to B32P4 assembly, with optimizations: SSA, a graph-colouring register allocator, inlining of small functions, and an instruction scheduler for the pipeline.

```bash
make -C Toolchain                            # the tools and libc
fpgc c run program.c                         # compile, link with libc and run on b32emu
fpgc c run --iss program.c                   # the same, in b32sim with all devices
```

b32cc compiles one C file to assembly. By hand, each file of a program is compiled and assembled to an object, then linked with the start code and the libraries:

```bash
Toolchain/b32cc/b32cc -I Toolchain/libc/include program.c -o program.asm
Toolchain/b32as/b32as -c program.asm program.o
Toolchain/b32ld/b32ld --gc-sections -o program.bin Toolchain/libc/build/crt0.o program.o \
    Toolchain/libc/build/libc.a Toolchain/libc/build/librt.a
```

The image runs from address 0, as the boot ROM loads it. `main`'s return value, or `exit`'s, is in r1 when the program returns to the boot ROM.

C names get the prefix `C_` in the assembly, so `main` is `C_main`. Functions take their arguments in r4 to r7 and return their result in r1 (and r2 for 64 bits); r8 to r11, sp (r13) and fp (r14) are kept across a call, and r15 holds the return address.
