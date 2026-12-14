; sections of every kind, out of order; the image puts text, then rodata, data, bss
.data counters
Counter:
    .dw 5
.text main
.global Main
Main:
    addr2reg Counter r1
    read 0 r1 r2
    addr2reg Table r3
    jump Helper
.bss buf
Buf:
    .zero 3
.rodata table
Table:
    .dw 1 2 3 Buf
.text helper
Helper:
    addr2reg Buf r4
    beq r1 r2 Main
    savpc Table r5
    halt
