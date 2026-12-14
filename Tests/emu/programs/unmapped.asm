; Reads and writes outside every region: the GPU (not attached here), a hole, and the
; end of the address space below the I/O region.
Main:
    load32 0x05000000 r1
    read 0 r1 r2
    load32 0x10000000 r3
    load32 0xCAFEBABE r4
    write 0 r3 r4
    load32 0xFFFF7FFC r5
    readbu 0 r5 r6
    load32 0xFFFFFF00 r10
    read 8 r10 r7
    read 12 r10 r8
    halt
