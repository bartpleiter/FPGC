; Reading the ROM is fine; writing it is a bad address (in hardware mode: dropped,
; flagged).
Main:
    load32 0x04000000 r1
    read 0 r1 r2
    load32 0x12345678 r3
    write 0 r1 r3
    read 0 r1 r4
    load32 0xFFFFFF00 r10
    read 8 r10 r5           ; ERR_STATUS
    read 12 r10 r6          ; ERR_PC
    halt
