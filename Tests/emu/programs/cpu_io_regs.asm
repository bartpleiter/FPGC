; The CPU-internal registers as plain storage: PC_BACKUP, SP (8 bits), INT_ENABLE (1 bit).
Main:
    load32 0xFFFFFF00 r10
    load32 0x87654321 r1
    write 0 r10 r1
    write 4 r10 r1
    write 16 r10 r1
    read 0 r10 r2
    read 4 r10 r3
    read 16 r10 r4
    write 16 r10 r0
    read 16 r10 r5
    write 8 r10 r0          ; clears the error register (nothing set)
    read 8 r10 r6
    read 12 r10 r7
    halt
