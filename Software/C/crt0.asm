; Minimal B32P4 startup for C programs.
;
; Calls main(), sends the return value to the UART, then halts. The stack is
; the top of the 64 MiB SDRAM; the frame pointer starts at zero. The interrupt
; vector is not set up yet: the minimal C toolchain does not support interrupts.

Main:
    load32 0 r14               ; frame pointer
    load32 0x03FFFFC r13       ; stack top, just past the 64 MiB SDRAM
    savpc r15
    add r15 12 r15             ; return to the instruction after jump main
    jump main
    load32 0xFFFF8000 r2       ; UART transmit register
    write 0 r2 r1              ; send main's return value
    halt
