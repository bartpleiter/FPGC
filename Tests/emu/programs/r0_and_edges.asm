Main:
    load 5 r0      ; r0 stays 0
    add r0 1 r1
    load32 0x80000000 r2
    shiftrs r2 31 r3
    shiftr r2 31 r4
    shiftl r1 31 r5
    sub r0 r1 r6
    slt r6 r1 r7
    sltu r6 r1 r8
    load 0xFFFF r9
    loadhi 0x1234 r9
    xor r9 0x7FFF r10
    and r10 0x7FF r11
    halt
