; CCACHE redirects to the next instruction (the trace shows it), but it isn't a jump:
; an interrupt that is pending at a CCACHE isn't taken there. It waits for the next
; jump, here the HALT, so PC_BACKUP is the HALT's address.
; interrupt 4 at step 10
    jump Main
    jump Interrupt
Interrupt:
    load32 0xFFFFFF00 r10
    read 0 r10 r2               ; PC_BACKUP: the HALT
    readintid r1
    reti
Main:
    load 0 r6
    ccache
    load 1 r1
    load 2 r1
    load 3 r1
    add r6 1 r6
    ccache
    add r6 1 r6                 ; expected=r6=2
    halt
