; The UART without its interrupt. STATUS bit 0 says a byte is waiting; RECEIVE takes
; one, and reads 0 when none is waiting; TRANSMIT reads 0; CONTROL keeps bit 0. The
; bytes arrive at step 30, while the program polls. It sends them back in reverse.
; devices
; uart input "hi!" at step 30
    load32 0xFFFF8000 r10       ; the UART
    read 4 r10 r1               ; nothing waiting: expected=r1=0
    read 0 r10 r2               ; TRANSMIT reads 0: expected=r2=0
    load 3 r3
    write 12 r10 r3             ; CONTROL = 1: the interrupt (no INT_ENABLE here)
    read 12 r10 r4              ; expected=r4=1
    write 12 r10 r0
Wait:
    read 8 r10 r5
    and r5 1 r5
    beq r5 r0 Wait
    read 4 r10 r6               ; 'h'
    read 4 r10 r7               ; 'i'
    read 4 r10 r8               ; '!'
    read 8 r10 r9               ; expected=r9=0
    write 0 r10 r8
    write 0 r10 r7
    write 0 r10 r6
    write 4 r10 r6              ; a write to RECEIVE is ignored
    load 10 r1
    write 0 r10 r1              ; '\n'
    halt
