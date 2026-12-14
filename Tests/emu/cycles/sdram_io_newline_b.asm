; runs from SDRAM
; nop at a new line, nop, bus write, nop
main:
    load32 0xffff8000 r15
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    write 4 r15 r1
    nop
    nop
    nop
    nop
    halt
