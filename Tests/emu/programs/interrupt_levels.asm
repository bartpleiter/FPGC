; Device interrupts are levels; an interrupt becomes pending when its level rises. The
; timer's level (1) is its flag while its interrupt is enabled: the handler clears the
; flag, and each expiry is a new edge. The UART's level (2) is high while a byte is
; waiting and its interrupt is enabled. The handler takes one byte only, so the level
; stays high and there is no new edge: the rest waits until the main loop reads it.
; runs from SDRAM
; devices
; uart input "abc" at step 40
    jump Main
    jump Interrupt
Interrupt:
    readintid r1
    load 1 r2
    beq r1 r2 Timer
    read 0xFFFF8004 r0 r3       ; RECEIVE: one byte
    write 0xFFFF8000 r0 r3      ; send it
    add r8 1 r8                 ; UART interrupts
    reti
Timer:
    write 0xFFFF8208 r0 r0      ; clear the flag
    add r7 1 r7                 ; timer interrupts
    reti
Main:
    load 0 r7
    load 0 r8
    load 1 r1
    write 0xFFFF800C r0 r1      ; UART interrupt on
    load 3 r1
    write 0xFFFF8204 r0 r1      ; timer periodic, interrupt on
    load 25 r1
    write 0xFFFF8200 r0 r1      ; COUNT = 25
    load 150 r5
Loop:
    sub r5 1 r5
    bne r5 r0 Loop
    write 0xFFFF8204 r0 r0      ; timer off
Drain:
    read 0xFFFF8008 r0 r2
    beq r2 r0 Done
    read 0xFFFF8004 r0 r3
    add r3 0xE0 r3              ; upper case: - 32
    and r3 0xFF r3
    write 0xFFFF8000 r0 r3
    jump Drain
Done:
    halt                        ; expected=r8=1
