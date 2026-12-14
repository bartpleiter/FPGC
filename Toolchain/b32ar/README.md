# b32ar

The archiver for the object files of [b32as](../b32as): it puts them into a library for [b32ld](../b32ld), which takes only the objects a program needs.

```bash
Toolchain/b32ar/b32ar rcs lib.a one.o two.o
Toolchain/b32ar/b32ar t lib.a
```
