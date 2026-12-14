; The cycle counter counts steps (b32sim has no clock). A write to SNAPSHOT copies the
; count, LOW and HIGH read the copy, SNAPSHOT reads 0, writes to LOW and HIGH are
; ignored. The difference of two snapshots is the steps between them. A register that
; isn't there (0x0C) is a bad address: strict mode stops there.
; devices
    load32 0xFFFF8100 r10       ; the cycle counter
    write 0 r10 r0              ; snapshot
    read 4 r10 r1               ; LOW
    read 8 r10 r2               ; HIGH: expected=r2=0
    read 0 r10 r3               ; SNAPSHOT reads 0: expected=r3=0
    load 50 r5
Loop:
    sub r5 1 r5
    bne r5 r0 Loop
    write 4 r10 r5              ; ignored
    write 8 r10 r5              ; ignored
    write 0 r10 r0
    read 4 r10 r4
    sub r4 r1 r4                ; the steps in between
    read 12 r10 r6              ; no such register
    halt
