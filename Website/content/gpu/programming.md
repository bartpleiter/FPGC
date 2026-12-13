---
title: Programming
weight: 1
reader: programming
---

How a program makes a picture with the FSX: the eight memories that describe it, the registers, the frame interrupt, and when a change shows on the screen.

## The picture

The picture is 320 × 240 pixels. Each pixel comes from one of three layers, drawn from back to front:

| Layer | What it is |
| --- | --- |
| background | a map of 64 × 64 tiles (512 × 512 pixels), of which the screen shows 320 × 240, from the position in the scroll registers |
| sprites | 64 small pictures of 8 × 8 or 16 × 16 pixels, each at its own position |
| window | a map of 40 × 30 tiles, exactly the screen, which doesn't scroll |

Behind the layers is the backdrop, one colour. A layer's pixel with value 0 is transparent, so the layers and the backdrop behind it show through. Each layer can be switched off, and each takes its tiles from one of two pattern tables.

A pixel's colour goes through two steps: its value (1 to 3) selects one of the three colour indexes of its palette, and that index selects one of the 256 colours. For example, value 2 in palette 5 could be colour index 42, and colour 42 could be green. Changing colour 42 changes every pixel that uses it.

## The memories

Each memory has a slot of 16 KiB in the GPU region, and one 32-bit word per entry: entry n is at the slot's address + 4 × n.

| Address | Memory | Entries | An entry |
| --- | --- | --- | --- |
| `0x05000000` | patterns | 4,096: 2 tables × 256 tiles × 8 rows | a row of a tile |
| `0x05004000` | palettes | 32: 0 to 15 for the tiles, 16 to 31 for the sprites | the colour indexes of values 1, 2 and 3 |
| `0x05008000` | colours | 256 | a colour |
| `0x0500C000` | background tiles | 4,096: 64 × 64 | the tile of a position |
| `0x05010000` | background palettes | 4,096: 64 × 64 | the palette of that position, 0 to 15 |
| `0x05014000` | window tiles | 2,048, of which the first 40 × 30 are shown | the tile of a position |
| `0x05018000` | window palettes | 2,048 | the palette of that position, 0 to 15 |
| `0x0501C000` | sprites | 128: two per sprite | a sprite's position, or its tile and flags |

- Only word accesses (`read` and `write`) reach the memories. A byte or halfword access is a bad address, as is the rest of the GPU region after `0x0501FFFF`: see the [error register](../cpu/isa.md#error-register).
- A memory keeps only the bits of its entries (below). The other bits read as 0, and writes to them are ignored.
- An address past a memory's entries, but inside its slot, reaches entry n modulo the number of entries: address `0x05004080`, entry 32 of the palettes, is palette 0.
- The CPU can read and write every memory at any time, also while the picture is drawn. A write costs 3 extra cycles, as a device register, and a read 4, as a read from the ROM (see [Programming notes](../cpu/programming.md#the-bus)).
- The boot ROM clears all eight memories, so a program starts with every entry 0: see [Boot ROM](../boot.md).

### Patterns

A tile is 8 rows of 8 pixels, with 2 bits per pixel. Each row is one entry, with its leftmost pixel in bits [15:14]:

```text
bits     15:14 13:12 11:10  9:8   7:6   5:4   3:2   1:0
pixel      0     1     2     3     4     5     6     7

0x0FF0 = 00 00 11 11 11 11 00 00  ->  . . 3 3 3 3 . .
```

Row r of tile t in pattern table p is entry p × 2,048 + t × 8 + r, so tile t of table 0 starts at `0x05000000` + t × 32, and table 1 at `0x05002000`.

### Palettes and colours

| Memory | Bits | Meaning |
| --- | --- | --- |
| palettes | [31:24] | the colour index of value 3 |
| | [23:16] | the colour index of value 2 |
| | [15:8] | the colour index of value 1 |
| colours | [23:0] | the colour, as `0xRRGGBB` |

Palettes 0 to 15 are for the background and the window, 16 to 31 for the sprites.

### Maps

The background's position (column c, row r) is entry r × 64 + c of both the background's tiles and palettes, so the palette of a position is always `0x4000` after its tile. The window's position is entry r × 40 + c, with c from 0 to 39 and r from 0 to 29.

| Memory | Bits | Meaning |
| --- | --- | --- |
| tiles | [7:0] | the tile, from the layer's pattern table |
| palettes | [3:0] | the palette, 0 to 15 |

### Sprites

Sprite n has entries 2n and 2n + 1:

| Entry | Bits | Meaning |
| --- | --- | --- |
| 2n | [9:0] | x, from -512 to 511 (10 bits, two's complement) |
| | [25:16] | y, from -512 to 511 |
| 2n + 1 | [7:0] | the tile |
| | [11:8] | the palette: p is palette 16 + p |
| | 12 | flip in X |
| | 13 | flip in Y |
| | 14 | behind the background |
| | 15 | 16 × 16 instead of 8 × 8 |

- (x, y) is the sprite's top left pixel on the screen. Pixels off the screen aren't drawn, so a sprite can be partly off the screen on every side.
- A 16 × 16 sprite is four tiles: tile t and t + 1 on top, and t + 16 and t + 17 below, wrapping around within the 256 tiles. With the pattern table seen as a sheet of 16 × 16 tiles, that's a square of 2 × 2 tiles.
- The flips flip the whole sprite, also a 16 × 16 one.
- When sprites overlap, the one with the lower number is in front.
- A sprite that's behind the background is only drawn where the background is transparent: where its pixel has value 0, or everywhere when the background is switched off. It's still drawn over the sprites behind it, so a sprite behind the background with a lower number hides a sprite with a higher number where the background is transparent, and that other sprite shows where the background is opaque.
- There's no limit on the number of sprites on a line.
- There's no bit to switch a sprite off. A sprite that isn't used is moved off the screen, for example to y = -16. After the boot ROM's clear, every sprite is an 8 × 8 sprite at (0, 0) showing tile 0, so a program that uses sprites either keeps tile 0 empty or moves the unused sprites away.

## Registers

The FSX is device 10 (see [I/O devices](../io/_index.md)):

| Address | Register | Read | Write |
| --- | --- | --- | --- |
| `0xFFFF8A00` | SCROLL_X | bits [8:0]: the background's x scroll | bits [8:0] |
| `0xFFFF8A04` | SCROLL_Y | bits [8:0]: the background's y scroll | bits [8:0] |
| `0xFFFF8A08` | LAYERS | the bits below | the bits below |
| `0xFFFF8A0C` | BACKDROP | bits [7:0]: the backdrop's colour index | bits [7:0] |
| `0xFFFF8A10` | STATUS | bit 0: a frame was drawn | any value: clears bit 0 |
| `0xFFFF8A14` | CONTROL | bit 0: interrupt 6 is enabled | bit 0 |

| LAYERS bit | Meaning |
| --- | --- |
| 0 | draw the background. Without it, the background's pixels are the backdrop. |
| 1 | draw the sprites |
| 2 | draw the window |
| 4 | the background's tiles come from pattern table 1, instead of 0 |
| 5 | the sprites' tiles come from pattern table 1 |
| 6 | the window's tiles come from pattern table 1 |

After a reset, every register is 0: no layers, the backdrop is colour index 0, and the interrupt is disabled.

The screen's top left pixel is pixel (SCROLL_X, SCROLL_Y) of the background. The background wraps around: right of column 63 comes column 0 again, and below row 63 comes row 0. Only bits [8:0] are kept, so a program that adds 1 to SCROLL_X every frame scrolls on forever: 512 is written as 0.

## The frame flag and interrupt 6

Bit 0 of STATUS becomes 1 once per frame, 59.5 times per second (every 1,680,000 cycles), right after the last line of the picture is shown. It stays 1 until STATUS is written. With bit 0 of CONTROL set, the flag gives interrupt 6, and the handler writes STATUS to clear it, as on the [I/O devices](../io/_index.md#interrupts) page.

## When a change shows

The screen gets the picture as 640 × 480: 525 output lines of 3,200 cycles (32 µs), of which 480 are shown (see [Interface](interface.md#video-timing)). Each picture line is shown on two output lines, and is drawn into a line buffer during the two output lines before: picture line k is drawn while line k - 1 is shown. Line 0 is drawn in the last two output lines of the pause between two frames.

```text
   shown: picture lines 0 to 239      pause: 45 output lines
|<------------- 15.36 ms ------------->|<--- 1.38 ms --->|<- 64 µs ->|
                                       ^                 ^
                                  frame flag        line 0 is drawn
```

- The registers are taken when the drawing of a line starts. A register written while line k is drawn changes line k + 1 and the lines after it.
- The drawing of line k (from 1 to 239) starts (43 + 2k) × 3,200 cycles after the frame flag is set. A program can use that, with the timer, to change a register at a certain line, for a split screen such as a status bar above a scrolling level.
- A memory written while a line is drawn may or may not show in that line, and shows in the lines drawn after it.
- The colours are the exception: they're looked up while a pixel is shown, not while it's drawn. A colour written now shows from the next pixel on the screen.
- So a program that changes the picture between two frames, without showing half of a change, waits for the frame flag and makes its changes in the next 1.38 ms (137,600 cycles), before line 0 of the next frame is drawn. A change that takes longer shows from the line that's drawn after the write.

## Examples

Text in the window, with a font in pattern table 0 where tile n is the character with ASCII code n, palette 0 for the text, and the window on:

```text
    load32 0x050141E0 r1        ; the window's tiles: row 3, column 0 (3 * 40 * 4)
    load 72 r2                  ; 'H'
    write 0 r1 r2
    load 105 r2                 ; 'i'
    write 4 r1 r2               ; column 1
    load 4 r1                   ; LAYERS: only the window, pattern table 0
    write 0xFFFF8A08 r0 r1
```

Waiting for the frame flag without an interrupt, and then scrolling by one pixel:

```text
Wait:
    read 0xFFFF8A10 r0 r1       ; STATUS
    beq r1 r0 Wait
    write 0xFFFF8A10 r0 r0      ; clear the flag
    read 0xFFFF8A00 r0 r1       ; SCROLL_X
    add r1 1 r1
    write 0xFFFF8A00 r0 r1      ; the next frame moves one pixel
```

Sprite 0 as a 16 × 16 sprite of tiles 4, 5, 20 and 21, with palette 19, at (100, 60):

```text
    load32 0x0501C000 r1        ; sprite 0
    load32 0x003C0064 r2        ; y = 60, x = 100
    write 0 r1 r2
    load32 0x8304 r2            ; 16 x 16, palette 16 + 3, tile 4
    write 4 r1 r2
```

Moving it is writing its first entry again. A position on the left or top, such as x = -8, is written as its 10-bit two's complement: `0x3F8`.
