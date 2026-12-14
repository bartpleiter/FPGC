; Every access size at every lane, with sign and zero extension, in SDRAM.
Main:
    load32 0x2000 r13
    load32 0x8091A2B3 r1
    write 0 r13 r1
    writeb 4 r13 r1         ; low byte to each lane of the word at 0x2004
    writeb 5 r13 r1
    writeb 6 r13 r1
    writeb 7 r13 r1
    writeh 8 r13 r1         ; low half to both halves of 0x2008
    writeh 10 r13 r1
    read 0 r13 r2
    readb 0 r13 r3
    readb 1 r13 r4
    readb 2 r13 r5
    readb 3 r13 r6          ; 0x80: negative
    readbu 3 r13 r7
    readbu 2 r13 r8
    readh 0 r13 r9          ; 0xA2B3: negative
    readh 2 r13 r10
    readhu 0 r13 r11
    readhu 2 r13 r12
    read 4 r13 r14
    read 8 r13 r15
    halt
