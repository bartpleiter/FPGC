# b32ld

The linker for B32P4, the CPU of the [FPGC](https://fpgc.bartpleiter.com). It joins object files from [b32as](../b32as) and archives from [b32ar](../b32ar) into one image.

```bash
Toolchain/b32ld/b32ld -o program.bin start.o program.o lib.a
Toolchain/b32ld/b32ld --gc-sections --map program.map -o program.bin start.o program.o lib.a
```

`--base` is the address of the first word, 0 by default. `--gc-sections` leaves out the sections nothing refers to, and `--map` writes where each symbol ended up.
