---
title: C compiler
weight: 3
reader: programming
---

`fpgc c` compiles a single C file for B32P4 and produces a binary image. The
compiler is [cproc](https://github.com/michaelforney/cproc) (frontend) and
[QBE](https://c9x.me/compile/) (backend), both vendored in `Toolchain/` and
retargeted to B32P4.

```bash
fpgc c build hello.c               # writes build/c/programs/hello/hello.bin
fpgc c build hello.c --base 0      # a program loaded into SDRAM
fpgc c test                        # compile and run the C tests in b32sim
```

## The pipeline

```text
hello.c ──cpp──> source.i ──cproc──> source.qbe ──qbe──> program.s
                                                          │
Software/C/crt0.asm ─────────────────────────────────────┴──> b32asm ──> binary
```

- **cpp** preprocesses the source.
- **cproc** turns C into QBE IR with `-t b32p4` (32-bit ints, pointers and longs).
- **QBE** emits B32P4 assembly: plain labels, `;` comments, `.dw` data words and
  `.ds` strings, so the output assembles with [b32asm](assembler.md) directly.
- **crt0** sets up the frame pointer and stack, calls `main()`, sends the return
  value over UART and halts.

`fpgc c build` builds `cproc` and QBE with `make` on first use. The binaries and
all intermediates go to `build/c/`, never into the source tree.

## Calling convention

| Register | Use | Preserved by callee |
| --- | --- | --- |
| `r1` | return value | no |
| `r2`, `r3` | temporaries | no |
| `r4`–`r7` | arguments 1–4 | no |
| `r8`–`r11` | locals | yes |
| `r12` | scratch | no |
| `r13` | stack pointer | — |
| `r14` | frame pointer | — |
| `r15` | return address | — |

The stack starts at `0x03FFFFC`, the top of the 64 MiB SDRAM. Stack arguments
are passed above the caller's frame. The UART transmit register is at
`0xFFFF8000`.

## What is not there yet

This is the first, minimal version of the toolchain:

- one C file per program; no linker or separate assembly files;
- no libc, `libfpgc` or header files; use raw addresses and `cpp` definitions;
- no interrupt handlers — `crt0` does not install a vector;
- no 64-bit integers and no floating point, like B32P4 itself;
- no `volatile`: use ordinary stores to I/O addresses, since QBE will not cache
  a load across an intervening store to the same address.

Larger programs, a standard library and a linker are the next steps.
