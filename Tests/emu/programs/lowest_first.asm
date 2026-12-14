; Interrupts 6, 4 and 1 come at the same step and 5 a little later, all during the
; divides, so all four are pending at the loop's first branch. They're taken one at a
; time, the lowest pending number first, each at the first jump after RETI (the loop's
; branch). The handler shifts each number into r7: 0x1456.
; interrupt 6 at step 9
; interrupt 4 at step 9
; interrupt 1 at step 9
; interrupt 5 at step 11
    jump Main
    jump Interrupt
Interrupt:
    readintid r1
    shiftl r7 4 r7
    or r7 r1 r7
    reti
Main:
    load 0 r7
    load 100 r4
    divu r4 r4 r5
    divu r4 r5 r5
    divu r4 r5 r5
    divu r4 r5 r5
    divu r4 r5 r5
    load 20 r5
Loop:
    sub r5 1 r5
    bne r5 r0 Loop
    halt                        ; expected=r7=0x1456
