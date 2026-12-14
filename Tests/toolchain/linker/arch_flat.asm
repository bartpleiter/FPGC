; arch_main.asm, arch_f.asm, arch_g.asm in the order the linker takes them
Main:
    jump F
F:
    addr2reg G r1
    halt
G:
    .dw 1 2
