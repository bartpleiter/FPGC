; runs from SDRAM
; a jump at word 6 of a cached line to word 0 of the next line (not cached)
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
    jump far
    nop
far:
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    halt
