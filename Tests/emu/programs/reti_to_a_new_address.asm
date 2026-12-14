; The handler writes a new return address to PC_BACKUP, so RETI goes to Skip and the
; loop is left early. A second interrupt then returns to an address in the I/O region,
; which isn't code: a bad jump target (strict mode stops there; hardware mode records it
; and the trace shows where the CPU went).
; interrupt 2 at step 20
; interrupt 3 at step 60
    jump Main
    jump Interrupt
Interrupt:
    readintid r1
    load32 0xFFFFFF00 r10
    load 2 r11
    beq r1 r11 First
    load32 0xFFFF8000 r12       ; not code
    write 0 r10 r12
    reti
First:
    addr2reg Skip r12
    write 0 r10 r12             ; PC_BACKUP = Skip
    reti
Main:
    load 0 r6
    load 1000 r5
Loop:
    sub r5 1 r5
    bne r5 r0 Loop
    load 7 r6                   ; skipped
Skip:
    load 60 r5
Loop2:
    sub r5 1 r5
    bne r5 r0 Loop2
    halt
