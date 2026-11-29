# cproc (B32P4 configuration)

The [cproc](https://github.com/michaelforney/cproc) C11 frontend, configured
to emit QBE IR for B32P4 (ILP32, signed char). It is used by `fpgc c build`
together with [QBE](../qbe/README.md) and [b32asm](../b32asm/README.md).

Build and run:

```bash
make -C Toolchain/cproc
build/c/cproc/cproc -t b32p4 -o program.qbe program.i
```

All object files and the binary go to `build/c/cproc`, not the source tree.
This is a C project, so it is not a Python package; `fpgc c` builds it with
`make`.
