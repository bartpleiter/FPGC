# libc

The C library of [b32cc](../b32cc), for the [FPGC](https://fpgc.bartpleiter.com): C99's headers, `printf` and `scanf`, `malloc`, `string.h`, a full `math.h`, and the floating-point arithmetic in software.

`make -C Toolchain` builds it into `build/`:

- `crt0.o`, the start code: it sets the stack, calls `main`, and returns to the boot ROM with the status in r1;
- `libc.a`, the library;
- `librt.a`, the runtime b32cc calls for what B32P4 doesn't do in hardware: floating point, and 64-bit division.

The memory a program uses:

```text
0x00000000  the program, then its data
0x01000000  the heap, up to 0x03000000
0x03000000  a RAM disk, if one was put there: files and arguments for the program
0x04000000  the top of the stack, which grows down
```

Standard output goes to the UART, standard error is discarded, and standard input is empty.
