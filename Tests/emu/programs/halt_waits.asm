; HALT is a jump to itself, so an interrupt is taken there instead of the HALT, and
; RETI returns to the HALT. Interrupt 1 is pending at the HALT; the handler counts.
; interrupt 1 at step 9
    jump Main
    jump Interrupt
Interrupt:
    add r6 1 r6
    reti
Main:
    load 0 r6
    load 100 r4
    divu r4 r4 r5
    halt                        ; expected=r6=1
