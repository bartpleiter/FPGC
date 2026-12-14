; Hardware mode: the error register keeps the first kind and its pc; later ones only add
; flags. Then a write clears it.
Main:
    load32 0x1001 r13
    read 0 r13 r1           ; unaligned
    load32 0x10000000 r3
    read 0 r3 r2            ; unmapped
    load32 0xFFFFFF00 r10
    read 8 r10 r4
    read 12 r10 r5
    write 8 r10 r0
    read 8 r10 r6
    read 12 r10 r7
    halt
