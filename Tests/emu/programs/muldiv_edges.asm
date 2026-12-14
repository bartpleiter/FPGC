; Multiply and divide at the edges: the most negative number, -1, 0, a division by zero.
Main:
    load32 0x80000000 r1
    load32 0xFFFFFFFF r2
    load 7 r3
    mults r1 r2 r4
    multu r1 r2 r5
    mulshi r1 r2 r6
    multuhi r1 r2 r7
    divs r1 r2 r8
    mods r1 r2 r9
    divu r1 r3 r10
    divs r2 r3 r11
    mods r2 r3 r12
    divu r3 r0 r13
    divs r3 r0 r14
    modu r3 r0 r15
    mods r1 r0 r4
    multfp r1 r3 r5
    divfp r3 r2 r6
    divfp r3 r0 r7
    mults r2 0x7FF r8
    divu r1 0x10 r9
    halt
