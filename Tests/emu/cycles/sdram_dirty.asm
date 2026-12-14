; a dirty miss: write a line, then read a line with the same index (128 lines * 32 bytes = 4096 apart)
main:
    load 200 r1
loop:
    sub r1 1 r1
    bne r1 r0 loop
    load32 0x10000 r2
    write 0 r2 r1
    nop
    nop
    nop
    read 4096 r2 r3
    nop
    halt
