; `load Label` with a label above 0xFFFF: b32asm rejects it, and so must b32ld (an ABS16 relocation)
.text main
Main:
    load Big r2
    halt
.bss pad
Pad:
    .zero 70000
Big:
    .zero 1
