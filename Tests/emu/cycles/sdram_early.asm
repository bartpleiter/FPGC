; a read miss right after the start (the reset walk still running)
main:
    load32 0x10000 r2
    read 0 r2 r3
    nop
    halt
