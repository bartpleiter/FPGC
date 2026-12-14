; The instruction right after a write to INT_ENABLE may still use the old value. Here
; interrupt 1 is pending when the program writes 0 to INT_ENABLE, and the jump right
; after the write still takes it. Its RETI enables interrupts again, so the program
; writes 0 once more. Interrupt 2 then comes while interrupts are off, and waits.
; Writing 1 takes effect at once: the next jump takes 2. The handler shifts each number
; into r7: 0x12.
; interrupt 1 at step 11
; interrupt 2 at step 25
    jump Main
    jump Interrupt
Interrupt:
    readintid r1
    shiftl r7 4 r7
    or r7 r1 r7
    reti
Main:
    load 0 r7
    load32 0xFFFFFF00 r10
    divu r10 r10 r5
    divu r10 r10 r5
    write 16 r10 r0             ; INT_ENABLE = 0
    jump Off                    ; still takes interrupt 1; RETI enables again
Off:
    write 16 r10 r0             ; INT_ENABLE = 0 again
    load 20 r5
Wait:
    sub r5 1 r5
    bne r5 r0 Wait              ; interrupt 2 waits
    load 1 r1
    write 16 r10 r1             ; INT_ENABLE = 1
    jump On                     ; takes interrupt 2
On:
    halt                        ; expected=r7=0x12
