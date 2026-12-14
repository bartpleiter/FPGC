; The device region with nothing attached: reads give 0, writes go nowhere (but are in
; the trace).
Main:
    load32 0xFFFF8000 r15
    load32 0xDEADBEEF r1
    write 0 r15 r1
    writeb 0x105 r15 r1
    writeh 0x7EFE r15 r1
    read 0 r15 r2
    readb 0x105 r15 r3
    readhu 0x7EFE r15 r4
    halt
