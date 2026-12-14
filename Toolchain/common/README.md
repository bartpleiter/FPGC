# common

The code that more than one tool of the toolchain uses. Each tool compiles these files into its own program.

- `util.h`, `util.c`: error messages, memory, reading a file (all tools)
- `obj.h`, `obj.c`: the object file, written and read (b32as, b32ar, b32ld, b32objdump)
- `archive.h`, `archive.c`: reading an archive (b32ar, b32ld, b32objdump)
- `isa.h`, `isa.c`: the opcodes and mnemonics of B32P4 (b32as, b32objdump)

The headers describe the formats of the object file and the archive.
