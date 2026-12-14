; A reset resets the devices too: the timer stops and forgets its count, the cycle
; counter starts again from 0, the UART's interrupt is disabled and the LED goes off.
; Bytes that are waiting at the UART stay (they're on the PC's side). The program runs
; again from the start; the second time it reads what the first run left.
; devices
; uart input "xy" at step 3
; reset at step 30
    load32 0xFFFF8000 r10
    read 12 r10 r1              ; UART CONTROL: 0 after the reset
    read 0x300 r10 r2           ; LED: 0 after the reset
    read 0x200 r10 r3           ; timer COUNT: 0 after the reset
    write 0x100 r10 r0
    read 0x104 r10 r4           ; cycle counter: small after the reset
    read 8 r10 r5               ; UART STATUS: 1, the bytes stay
    load 1 r6
    write 12 r10 r6             ; UART interrupt on
    write 0x300 r10 r6          ; LED on
    load 1000 r6
    write 0x200 r10 r6          ; timer COUNT = 1000
    load 100 r7
Loop:
    sub r7 1 r7
    bne r7 r0 Loop
    read 4 r10 r8               ; 'x'
    halt
