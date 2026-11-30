; A small picture on the FSX for the system test: tile 1 (pixel values 0 to 3, twice)
; in the background at columns 0, 1 and 39 of row 5 (lines 40 to 47), as sprite 0 at
; (100, 41), and in the window at column 20 of row 5, over a backdrop of colour 2.
; Then it prints "fsx" and halts. The FSX goes on showing the picture.

.equ UART_TRANSMIT 0xFFFF8000
.equ FSX_LAYERS 0xFFFF8A08
.equ FSX_BACKDROP 0xFFFF8A0C
.equ PATTERNS 0x05000000
.equ PALETTES 0x05004000
.equ COLOURS 0x05008000
.equ BG_ROW_5 0x0500C500        ; 5 * 64 * 4
.equ WINDOW_ROW_5 0x05014320    ; 5 * 40 * 4
.equ SPRITES 0x0501C000

    load32 COLOURS r1
    load32 0xFFFFFF r2
    write 4 r1 r2               ; 1: white
    load32 0xE04040 r2
    write 8 r1 r2               ; 2: red
    load32 0x4060E0 r2
    write 12 r1 r2              ; 3: blue
    load32 PALETTES r1
    load32 0x03020100 r2        ; values 1, 2, 3 are colours 1, 2, 3
    write 0 r1 r2               ; tile palette 0
    write 64 r1 r2              ; sprite palette 0
    load32 PATTERNS r1
    load 0x1B1B r2              ; 01230123
    load 8 r3
Rows:
    write 32 r1 r2              ; tile 1
    add r1 4 r1
    sub r3 1 r3
    bne r3 r0 Rows
    load 1 r2
    load32 BG_ROW_5 r1
    write 0 r1 r2
    write 4 r1 r2
    write 156 r1 r2             ; column 39
    load32 WINDOW_ROW_5 r1
    write 80 r1 r2              ; column 20
    load32 SPRITES r1
    load32 0x00290064 r3        ; y 41, x 100
    write 0 r1 r3
    write 4 r1 r2               ; tile 1
    load 2 r2
    write FSX_BACKDROP r0 r2
    load 7 r2
    write FSX_LAYERS r0 r2
    addr2reg Text r1
Print:
    readbu 0 r1 r2
    beq r2 r0 Done
    write UART_TRANSMIT r0 r2
    add r1 1 r1
    jump Print
Done:
    halt

Text:
    .ds "fsx\r\n"
