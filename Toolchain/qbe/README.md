# QBE (B32P4 backend)

The [QBE](https://c9x.me/compile/) optimizer and code generator, with a
`b32p4` backend that emits assembly for [b32asm](../b32asm/README.md). Based on
the `b32p3` backend from [FPGC-reference](https://github.com/bartpleiter/FPGC-reference).

Build and run:

```bash
make -C Toolchain/qbe
build/c/qbe/qbe -t b32p4 -o program.s program.qbe
```

All object files and the binary go to `build/c/qbe`, not the source tree. This
is a C project, so it is not a Python package; `fpgc c` builds it with `make`.
