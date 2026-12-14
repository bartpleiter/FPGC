; numbers: decimal, hex, binary, negative, with _ between digits; characters
Start:
    load32 0x1234_5678 r1
    load32 -1 r2
    load32 0xFFFFFFFF r3
    load32 0b1010_0101 r4
    load32 -2147483648 r5
    load 1_000 r6
    add r1 -7 r7
    add r1 'A' r8
    add r1 '\n' r9
    add r1 '\'' r10
    load 0x7FFF r11
    loadhi 0xFFFF r11
    .dw 0 1 -1 0x8000_0000 0b1 'z'
    .dw Start End
End:
    halt
