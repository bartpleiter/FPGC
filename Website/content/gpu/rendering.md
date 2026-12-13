---
title: Rendering
weight: 3
reader: rtl
---

How the FSX draws its picture: the memories, the video timing that starts the drawing of each line, the renderer, and the line buffers. The path from the line buffers to the pins is on the [Video output](video-output.md) page.

## Modules

The RTL is in `Hardware/gpu/`:

| Module | What it does |
| --- | --- |
| `fsx` | the top level: the registers, the eight memories, the line buffers, the colour lookup, and the other modules |
| `fsx_ram` | one memory: a block RAM with a port for the CPU and a read port for the renderer |
| `fsx_timing` | the counters of the 640 × 480 signal: the pixel enable, the syncs, when to draw which line, and the frame flag |
| `fsx_renderer` | draws one picture line into a line buffer |
| `tmds_encoder` | one lane's TMDS encoder |
| `hdmi_serializer` | sends the symbols on the pins, on the 25 and 125 MHz clocks |

## Memories

Each of the eight memories is an `fsx_ram`: a block RAM with one entry per word, only as wide as its entry, with two ports on `clk`:

- The CPU's port reads and writes. A write also gives the written word as its read, so the CPU never sees an old value.
- The renderer's port only reads. Its word comes a cycle after the address.

The two maps are each two memories, the tiles and the palettes, which the renderer reads at the same address. The sprites memory keeps 26 bits per entry, which `fsx` packs from the two kinds of entries: x and y from an even entry, the 16 bits of tile and flags from an odd one.

The memories have no reset, and keep their contents during a reset. The boot ROM clears them.

## Timing

`fsx_timing` divides `clk` by 4 for the 25 MHz pixel clock: `pixel_enable` is 1 in every fourth cycle, and the counters `h` (0 to 799) and `v` (0 to 524) count at the pixel enable. Both count the shown pixels and lines first, and the blanking after them, as in the table on the [Interface](interface.md#video-timing) page. So the shown pixel at (`h`, `v`) is picture pixel (`h` / 2, `v` / 2), without offsets:

- `x` is `h` / 2, the entry of the line buffer to show.
- `line_odd` is bit 1 of `v`: whether the picture line on the screen is odd, which selects the line buffer to show.

At the start of an output line, `render` starts the drawing of a picture line, `render_line`:

| Output line `v` | Picture line drawn | Picture line shown |
| --- | --- | --- |
| 523 | 0 | none |
| 0 | 1 | 0 |
| 2 | 2 | 1 |
| 2k - 2 | k | k - 1 |
| 476 | 239 | 238 |
| 478 | none | 239 |

So a line is drawn in the two output lines before it's shown, 6,400 cycles, and the line buffer that's drawn is never the one that's shown. `frame_drawn` sets the frame flag at the start of output line 480, after the last shown line. After a reset, `v` starts at 522, so line 0 is drawn before the first frame.

## Line buffers

There are two line buffers, one for the even picture lines and one for the odd ones, each 512 entries of 9 bits (the renderer only uses the first 320):

| Bits | Meaning |
| --- | --- |
| [8] | the background's pixel is opaque here |
| [7:0] | the colour index |

Each buffer has one read address, which is the renderer's while it draws into that buffer, and the display's `x` otherwise. Its write port is the renderer's only. A buffer is read while it's shown and written while it's drawn, which are never the same line.

## The renderer

`fsx_renderer` draws a line when `start` is 1. It takes the line number, the scroll, the layers, the pattern tables and the backdrop at `start`, so the registers can change while it draws. It draws in three passes, in painter's order:

1. The background: 41 tiles, because with a scroll that isn't a multiple of 8, the first and the last tile are partly on the screen. Every pixel is written, with the backdrop's colour index where the pixel is transparent, and the opaque bit says whether it was. With the background off, every pixel is the backdrop, and none is opaque.
2. The sprites, from 63 down to 0, if they're on.
3. The window: 40 tiles, if it's on. Only its opaque pixels are written, and the opaque bit stays as the background left it.

The background and the window are the same states, with `window_pass` choosing the map, the row, the pattern table and the number of tiles. A tile takes 12 cycles: the map entry is read (2 cycles), then the pattern's row and the palette (2 cycles), then the 8 pixels, one per cycle.

Reading a sprite's two entries and checking whether it's on the line takes 4 cycles, and moving to the next sprite 1. A sprite that's on the line reads its pattern in between: the left tile's row, then the right tile's row (the second tile of a 16 × 16 sprite, unused by an 8 × 8 one), each with the palette. Then it writes 8 or 16 pixels, one per cycle:

| Part | Cycles |
| --- | --- |
| the background | 41 × 12 = 492 |
| a sprite that isn't on the line | 5 |
| an 8 × 8 sprite on the line | 16 |
| a 16 × 16 sprite on the line | 24 |
| the window | 40 × 12 = 480 |

So with every layer on, a line takes 1,292 cycles when no sprite is on it, and 2,508 at most, when all 64 sprites are 16 × 16 and on the line: well within the 6,400 cycles it has. That's why the FSX has no limit of sprites per line.

### Writing a pixel

A pixel goes through two stages after it's made, one cycle each:

```text
cycle         1               2                  3
make       pixel n         pixel n + 1        pixel n + 2
read                       entry of n         entry of n + 1
write                                         entry of n
```

In the first stage, the line buffer reads the entry at the pixel's x, for its opaque bit. In the second, the entry is written, or not:

| Pixel of | Written when | Opaque bit written |
| --- | --- | --- |
| the background | always | the pixel's value isn't 0 |
| a sprite in front | its value isn't 0 | as it was |
| a sprite behind the background | its value isn't 0, and the opaque bit is 0 | as it was |
| the window | its value isn't 0 | as it was |

A pixel with an x of 320 or more isn't written. The x is computed modulo 1,024, so a sprite at x = -8 has its first pixels at 1,016 to 1,023, which aren't written, and the rest at 0 to 7.

In cycle 3, the entry of pixel n + 1 is read while that of pixel n is written. Pixels that are made one after the other are always next to each other in x, because between two tiles or two sprites there are cycles without a pixel. So a read never needs the entry that's written in the same cycle.
