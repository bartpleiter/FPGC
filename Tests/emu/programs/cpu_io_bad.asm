; CPU I/O: only whole-word accesses to the five registers. ERR_PC isn't writable.
Main:
    load32 0xFFFFFF00 r10
    readb 0 r10 r1
    write 12 r10 r0
    writeh 8 r10 r0
    read 20 r10 r2
    read 8 r10 r3
    read 12 r10 r4
    halt
