# b32objdump

Shows the contents of an object file of [b32as](../b32as), or of an image: its sections, symbols and relocations, and its instructions as assembly.

```bash
Toolchain/b32objdump/b32objdump -d program.o       # the instructions
Toolchain/b32objdump/b32objdump -t -r program.o    # the symbols and relocations
Toolchain/b32objdump/b32objdump -d program.bin
```
