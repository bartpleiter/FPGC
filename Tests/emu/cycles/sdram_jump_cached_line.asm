; runs from SDRAM
; a jump to the next instruction at word 6 of a cached line, the next line not cached
main:
    load 2 r1
    nop
    nop
    nop
    nop
    nop
    nop
    nop
loop:
    nop
    nop
    nop
    sub r1 1 r1
    bne r1 r0 loop
    nop
    jump next
next:
    nop
    nop
    nop
    nop
    nop
    nop
    halt
