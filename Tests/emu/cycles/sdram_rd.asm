; read miss when the walk is long over, a read of the next word, a read hit, a read of another line
main:
    load 200 r1
loop:
    sub r1 1 r1
    bne r1 r0 loop
    load32 0x10000 r2
    read 0 r2 r3
    read 4 r2 r4
    nop
    nop
    read 8 r2 r5
    read 64 r2 r6
    nop
    halt
