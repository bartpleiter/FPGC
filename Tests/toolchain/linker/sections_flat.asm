; sections.asm laid out by hand as the linker must: text main, text helper, rodata, data, bss
Main:
    addr2reg Counter r1
    read 0 r1 r2
    addr2reg Table r3
    jump Helper
Helper:
    addr2reg Buf r4
    beq r1 r2 Main
    savpc Table r5
    halt
Table:
    .dw 1 2 3 Buf
Counter:
    .dw 5
Buf:
    .dw 0 0 0
