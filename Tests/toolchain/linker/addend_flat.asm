; addend.asm with a label at each target instead of the addend
Main:
    addr2reg T2 r1
    addr2reg Before r2
M16:
    halt
Before:
    .dw 7
Table:
    .dw 1
T1:
    .dw 2
T2:
    .dw 3
Ptrs:
    .dw T1 Before Ptrs M16
