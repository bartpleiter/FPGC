; An interrupt that is pending from the start waits until the boot ROM enables
; interrupts. The ROM's jump to 0 comes right after that write, and is a jump, so the
; interrupt is taken there: PC_BACKUP is the ROM's jump, and RETI runs it again.
; interrupt 2 at step 0
    jump Main
    jump Interrupt
Interrupt:
    load32 0xFFFFFF00 r10
    read 0 r10 r2               ; PC_BACKUP: the boot ROM's jump to 0
    readintid r1
    reti
Main:
    add r1 0 r3                 ; expected=r3=2
    halt
