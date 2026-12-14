; the archive case: arch_main.o, then an archive of arch_g.o, arch_h.o, arch_f.o in that order.
; The linker takes F's member (Main needs F), then G's (F needs G), never H's.
Main:
    jump F
