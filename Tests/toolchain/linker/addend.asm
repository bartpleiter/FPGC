; NAME+N and NAME-N (bytes) in .dw and addr2reg: ABS32, LO16 and HI16 with an addend
.text main
.global Main
Main:
    addr2reg Table+8 r1
    addr2reg Table-4 r2
    halt
.data table
Before:
    .dw 7
Table:
    .dw 1 2 3
Ptrs:
    .dw Table+4 Table-4 Ptrs+0 Main+16
