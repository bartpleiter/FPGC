; runs from SDRAM
; bus write at a new line, nop, bus write, nop
main:
    load32 0xffff8000 r15
    nop
    nop
    nop
    nop
    nop
    nop
    write 0 r15 r1
    nop
    write 4 r15 r1
    nop
    nop
    nop
    nop
    halt
