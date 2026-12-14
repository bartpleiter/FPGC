; the linker defines __bss_start, __bss_end and __end
.text main
Main:
    addr2reg __bss_start r1
    addr2reg __bss_end r2
    addr2reg __end r3
    halt
.data d
D:
    .dw 1
.bss b
B:
    .zero 2
