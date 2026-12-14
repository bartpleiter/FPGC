; The board: the LED keeps bit 0 of what's written, the switches read 0b1111 (all off),
; and a write to them is ignored. A register past them is a bad address.
; devices
    load32 0xFFFF8300 r10       ; the board
    read 0 r10 r1               ; LED: expected=r1=0
    load 3 r2
    write 0 r10 r2
    read 0 r10 r3               ; expected=r3=1
    read 4 r10 r4               ; switches: expected=r4=15
    write 4 r10 r0              ; ignored
    read 4 r10 r5               ; expected=r5=15
    read 8 r10 r6               ; no such register
    write 8 r10 r6
    halt
