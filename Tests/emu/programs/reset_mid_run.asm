; A reset in the middle of the loop. The program runs again from the boot ROM, with
; SDRAM loaded again. Registers keep their values, but after the reset they count as
; unwritten: the read of r9 stops in strict mode, and in hardware mode it reads the
; value from before the reset. Interrupts are disabled by the reset, and the boot ROM
; enables them again; interrupt 1 comes after the reset.
; interrupt 2 at step 15
; reset at step 40
; interrupt 1 at step 60
    jump Main
    jump Interrupt
Interrupt:
    readintid r1
    add r7 r1 r7
    reti
Main:
    load 0 r7
    load 20 r5
Loop:
    sub r5 1 r5
    bne r5 r0 Loop
    add r9 1 r9                 ; unwritten after the reset
    load 20 r5
Loop2:
    sub r5 1 r5
    bne r5 r0 Loop2
    halt
