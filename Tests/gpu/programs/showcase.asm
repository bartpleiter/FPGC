; A test picture for the FSX: a background of frames in four colours, scrolled by
; (4, 4); balls half off the screen in the corners; an arrow in the four flips; a ball
; behind the background, in front of another ball; and a bar of the window over a
; ball. Look at it with `fpgc gpu screenshot Tests/gpu/programs/showcase.asm`.

.equ FSX_SCROLL_X 0xFFFF8A00
.equ FSX_SCROLL_Y 0xFFFF8A04
.equ FSX_LAYERS 0xFFFF8A08
.equ FSX_BACKDROP 0xFFFF8A0C
.equ PATTERNS 0x05000000
.equ PALETTES 0x05004000
.equ COLOURS 0x05008000
.equ BG_TILES 0x0500C000
.equ BG_PALETTES 0x05010000
.equ SPRITES 0x0501C000
.equ TILE_1 0x05000020             ; tile t of table 0 is at PATTERNS + t * 32
.equ TILE_20 0x05000280
.equ WINDOW_TILES_BAR 0x050151A8     ; row 28, column 10: (28 * 40 + 10) * 4 = 0x11A8
.equ WINDOW_PALETTES_BAR 0x050191A8
.equ HIDDEN 0x03F00000             ; y = -16, x = 0
.equ BOOT_ROM 0x04000000

    addr2reg Colours r1
    load32 COLOURS r2
    load 16 r3
    savpc 8 r15
    jump Copy

    addr2reg Palettes r1
    load32 PALETTES r2
    load 32 r3
    savpc 8 r15
    jump Copy

    addr2reg Tiles r1               ; tiles 1 to 5
    load32 TILE_1 r2
    load 40 r3
    savpc 8 r15
    jump Copy

    addr2reg BallBottom r1          ; tiles 20 and 21
    load32 TILE_20 r2
    load 16 r3
    savpc 8 r15
    jump Copy

    ; The background: frames everywhere, the palette (row + column) mod 4
    load32 BG_TILES r1
    load32 BG_PALETTES r2
    load 0 r3
    load 4096 r4
    load 1 r5
Background:
    write 0 r1 r5
    shiftr r3 6 r6                  ; the row
    add r6 r3 r6                    ; row + 64 * row + column
    and r6 3 r6
    write 0 r2 r6
    add r1 4 r1
    add r2 4 r2
    add r3 1 r3
    bne r3 r4 Background

    ; The window: a bar of checkers in rows 28 and 29, columns 10 to 29
    load32 WINDOW_TILES_BAR r1
    load32 WINDOW_PALETTES_BAR r2
    load 2 r5
    load 4 r6
    load 2 r7
WindowRow:
    load 20 r3
WindowTile:
    write 0 r1 r5
    write 0 r2 r6
    add r1 4 r1
    add r2 4 r2
    sub r3 1 r3
    bne r3 r0 WindowTile
    add r1 80 r1                    ; column 10 of the next row
    add r2 80 r2
    sub r7 1 r7
    bne r7 r0 WindowRow

    ; The sprites: all hidden, then the first 11
    load32 SPRITES r1
    load32 HIDDEN r5
    load 64 r3
Hide:
    write 0 r1 r5
    write 4 r1 r0
    add r1 8 r1
    sub r3 1 r3
    bne r3 r0 Hide

    addr2reg Sprites r1
    load32 SPRITES r2
    load 22 r3
    savpc 8 r15
    jump Copy

    load 4 r1
    write FSX_SCROLL_X r0 r1
    write FSX_SCROLL_Y r0 r1
    load 2 r1                       ; dark blue
    write FSX_BACKDROP r0 r1
    load 7 r1                       ; all three layers, pattern table 0
    write FSX_LAYERS r0 r1
    jump BOOT_ROM

; Copies r3 words from r1 to r2. Changes r1 to r4.
Copy:
    read 0 r1 r4
    write 0 r2 r4
    add r1 4 r1
    add r2 4 r2
    sub r3 1 r3
    bne r3 r0 Copy
    jumpr 0 r15

Colours:
    .dw 0x000000 0xFFFFFF 0x202040 0xE04040     ; black, white, dark blue, red
    .dw 0x40C040 0x4060E0 0xF0D040 0x40D0D0     ; green, blue, yellow, cyan
    .dw 0xD040D0 0x808080 0x404040 0xF08020     ; magenta, grey, dark grey, orange
    .dw 0x804020 0xA0A0F0 0x206020 0xC0C0C0     ; brown, light blue, dark green, light grey

; Bytes 1, 2 and 3: the colours of values 1, 2 and 3
Palettes:
    .dw 0x09050A00 0x09030A00 0x09040A00 0x09060A00     ; 0 to 3: frames in blue, red, green, yellow
    .dw 0x010F0000                                      ; 4: the window's checkers
    .dw 0 0 0 0 0 0 0 0 0 0 0
    .dw 0x00010300 0x00010400 0x06000000 0x00010500     ; 16 to 19: red ball, green ball, arrow, blue ball
    .dw 0 0 0 0 0 0 0 0 0 0 0 0

Tiles:
    ; tile 1, a frame
    .dw 0xFFFF    ; 33333333
    .dw 0xEAAB    ; 32222223
    .dw 0xE00B    ; 32000023
    .dw 0xE00B    ; 32000023
    .dw 0xE00B    ; 32000023
    .dw 0xE00B    ; 32000023
    .dw 0xEAAB    ; 32222223
    .dw 0xFFFF    ; 33333333
    ; tile 2, a checker
    .dw 0xAA55    ; 22221111
    .dw 0xAA55    ; 22221111
    .dw 0xAA55    ; 22221111
    .dw 0xAA55    ; 22221111
    .dw 0x55AA    ; 11112222
    .dw 0x55AA    ; 11112222
    .dw 0x55AA    ; 11112222
    .dw 0x55AA    ; 11112222
    ; tile 3, an arrow to the top left
    .dw 0xFF00    ; 33330000
    .dw 0xF000    ; 33000000
    .dw 0xCC00    ; 30300000
    .dw 0xC300    ; 30030000
    .dw 0x00C0    ; 00003000
    .dw 0x0030    ; 00000300
    .dw 0x000C    ; 00000030
    .dw 0x0000    ; 00000000
    ; tile 4, the ball's top left
    .dw 0x0003    ; 00000003
    .dw 0x00FF    ; 00003333
    .dw 0x03D5    ; 00033111
    .dw 0x0F65    ; 00331211
    .dw 0x3DA9    ; 03312221
    .dw 0x36AA    ; 03122222
    .dw 0x35A9    ; 03112221
    .dw 0xF565    ; 33111211
    ; tile 5, the ball's top right
    .dw 0xC000    ; 30000000
    .dw 0xFF00    ; 33330000
    .dw 0x57C0    ; 11133000
    .dw 0x55F0    ; 11113300
    .dw 0x557C    ; 11111330
    .dw 0x555C    ; 11111130
    .dw 0x555C    ; 11111130
    .dw 0x555F    ; 11111133

BallBottom:
    ; tile 20, the ball's bottom left
    .dw 0xF555    ; 33111111
    .dw 0x3555    ; 03111111
    .dw 0x3555    ; 03111111
    .dw 0x3D55    ; 03311111
    .dw 0x0F55    ; 00331111
    .dw 0x03D5    ; 00033111
    .dw 0x00FF    ; 00003333
    .dw 0x0003    ; 00000003
    ; tile 21, the ball's bottom right
    .dw 0x555F    ; 11111133
    .dw 0x555C    ; 11111130
    .dw 0x555C    ; 11111130
    .dw 0x557C    ; 11111330
    .dw 0x55F0    ; 11113300
    .dw 0x57C0    ; 11133000
    .dw 0xFF00    ; 33330000
    .dw 0xC000    ; 30000000

; Two words per sprite: y << 16 | x, then the tile, palette and flags
Sprites:
    .dw 0x03F803F8 0x8004       ; 0: red ball at (-8, -8)
    .dw 0x03F80138 0x8104       ; 1: green ball at (312, -8)
    .dw 0x00E803F8 0x8304       ; 2: blue ball at (-8, 232)
    .dw 0x00E80138 0x9004       ; 3: red ball at (312, 232), flipped in X
    .dw 0x00640064 0x0203       ; 4: arrow at (100, 100)
    .dw 0x00640070 0x1203       ; 5: flipped in X
    .dw 0x00700064 0x2203       ; 6: flipped in Y
    .dw 0x00700070 0x3203       ; 7: flipped in both
    .dw 0x00D80096 0x8104       ; 8: green ball at (150, 216), under the window
    .dw 0x006400C8 0xC304       ; 9: blue ball at (200, 100), behind the background
    .dw 0x006C00D0 0x8004       ; 10: red ball at (208, 108), behind sprite 9
