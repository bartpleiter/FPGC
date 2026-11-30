; Writes and reads of the FSX's memories and registers through the bus. Every memory
; keeps only its bits, and an address past a memory's entries reaches one of them. The
; ISS gets the memories' words from its own model of the FSX, so they're compared.
; devices
    load32 0x05000000 r1        ; the patterns
    load32 0x12345678 r2
    write 8 r1 r2
    read 8 r1 r3                ; 5678
    load32 0x05004000 r1        ; the palettes
    load32 0xAABBCCDD r2
    write 4 r1 r2
    read 4 r1 r4                ; AABBCC00
    read 132 r1 r5              ; palette 33 is palette 1
    load32 0x05008000 r1        ; the colours
    write 0 r1 r2
    read 0 r1 r6                ; 00BBCCDD
    load32 0x0500C000 r1        ; the background's tiles and palettes
    write 0 r1 r2
    load32 0x05010000 r1
    write 0 r1 r2
    load32 0x0500C000 r1
    read 0 r1 r7                ; DD
    load32 0x05010000 r1
    read 0 r1 r8                ; D
    load32 0x05014000 r1        ; the window's tiles: 2,048 entries in the slot
    write 8 r1 r2
    load32 0x05016008 r9
    read 0 r9 r9                ; entry 2048 + 2 is entry 2: DD
    load32 0x0501C000 r1        ; a sprite's two words
    load32 0xFFFFFFFF r2
    write 0 r1 r2
    write 4 r1 r2
    read 0 r1 r10               ; 03FF03FF
    read 4 r1 r11               ; FFFF
    write 0xFFFF8A00 r0 r2      ; SCROLL_X
    read 0xFFFF8A00 r0 r12      ; 1FF
    write 0xFFFF8A08 r0 r2      ; LAYERS
    read 0xFFFF8A08 r0 r13      ; 77
    write 0xFFFF8A08 r0 r0
    read 0xFFFF8A14 r0 r14      ; CONTROL: 0
    halt
