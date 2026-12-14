; An interrupt in a loop. The handler reads its number, PC_BACKUP (the address of the
; loop's branch, where it was taken) and INT_ENABLE (0 in the handler), and returns.
; After RETI the loop goes on, and INT_ENABLE reads 1 again.
; interrupt 3 at step 20
    jump Main
    jump Interrupt
Interrupt:
    readintid r1                ; expected=r1=3
    load32 0xFFFFFF00 r10
    read 0 r10 r2               ; PC_BACKUP
    read 16 r10 r3              ; INT_ENABLE: expected=r3=0
    reti
Main:
    load 0 r1
    load 0 r2
    load 0 r3
    load 40 r5
Loop:
    sub r5 1 r5
    bne r5 r0 Loop
    load32 0xFFFFFF00 r10
    read 16 r10 r4              ; expected=r4=1
    halt
