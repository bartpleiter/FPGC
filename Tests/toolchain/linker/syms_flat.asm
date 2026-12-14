; syms.asm laid out by hand: the three symbols at the start of bss, its end, and the image's end
Main:
    addr2reg __bss_start r1
    addr2reg __bss_end r2
    addr2reg __end r3
    halt
D:
    .dw 1
__bss_start:
B:
    .dw 0 0
__bss_end:
__end:
