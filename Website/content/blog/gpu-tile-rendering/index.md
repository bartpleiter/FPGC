---
title: GPU part 1 - Tile rendering
date: 2026-11-30T01:00:00
authors:
  - name: Bart Pleiter
    link: https://github.com/bartpleiter
tags: [GPU]
---

The FPGC can now run programs, store them and start on its own. It basically acts like a big microcontroller. However, the FPGC is supposed to be a PC, so it needs a proper GPU to drive a display. This post starts a new series about the GPU of the FPGC, called FSX (Frame Synthesizer, I took inspiration for the name from the Graphics Synthesizer of the PlayStation 2). The GPU will be a lot more complex than a simple bitmap framebuffer, and the first part of this will be the tile-based rendering I'll discuss in this post.

<!--more-->

## Display specs

While VGA's standard resolution is 640 × 480 pixels, early computers and consoles often used a lower resolution like 320 × 240 pixels. Especially for bitmap or 3d graphics (which will come later), this lower resolution means 4x less pixels to process and store, and also fits the retro vibe more on the FPGC's display (I use a small 5 inch monitor in a custom 3d printed case). However, modern displays usually require at least the standard VGA resolution, so the GPU will need some hardware scaling to display the lower-resolution image over a 640 × 480 signal. More on that later, but for now it is important to know that internally the GPU will render at 320 × 240 pixels.

## Why tiles

A picture of 320 × 240 pixels, with one byte per pixel, takes 75 KiB of memory. That does not sound like much today, but the FPGA has 126 block RAMs of about 1 KiB each, and the CPU's caches already use a good part of them. The Nintendo Entertainment System (NES) had even less: 2 KiB of video memory for its maps, and the tiles themselves in the game cartridge. I like the idea of tile rendering: it saves a huge amount of memory, and it makes it very easy to render ascii text. That is why the design follows the NES design quite closely, especially since the NES's PPU (GPU) is documented extremely good [on the nesdev wiki](https://www.nesdev.org/wiki/PPU).

The trick is that most of a screen repeats. Text is made of the same few characters, and the levels of a game are made of the same few blocks. So instead of storing every pixel, the screen is cut into tiles of 8 × 8 pixels, and three small tables describe it:

- the pattern table: what each tile looks like. With 2 bits per pixel, a pixel has one of four values, so a tile takes 16 bytes.
- the map: which tile goes at each position of the screen
- the palettes: which colours the four values are

```text
 map: a tile per position        pattern of tile 'H'        palette
+-----+-----+-----+-----+        . 3 . . . 3 . .            0: transparent
| 'H' | 'i' | '!' |     |        . 3 . . . 3 . .            1: dark grey
+-----+-----+-----+-----+        . 3 3 3 3 3 . .            2: light grey
|     |     |     |     |        . 3 . . . 3 . .            3: white
+-----+-----+-----+-----+        . 3 . . . 3 . .
                                 . . . . . . . .
```

A whole screen of 40 × 30 tiles then needs 1,200 map entries and a pattern table of 256 tiles, a few KiB in total. It also makes text very easy: if tile n of the pattern table is the character with ASCII code n, a program writes the code of a character into the map, and it appears on the screen. That is how the terminal of the previous FPGC worked, and why I wanted to keep this design: it is a great example of how clever hardware made impressive graphics possible with tiny memories.

## How the NES did it

The NES's picture processing unit (PPU) works with exactly these tables:

- two pattern tables of 256 tiles with 2 bits per pixel, usually one for the background and one for the sprites
- a map (the nametable) of 32 × 30 tiles for a screen of 256 × 240 pixels
- a palette per area of 2 × 2 tiles, chosen from 4 background palettes of 3 colours each, plus one shared background colour. The colours themselves come from a fixed set of 64.
- scrolling, by telling the PPU where in a larger map the screen starts

The NES had to work with very little: its video memory was slow, and the CPU could only reach it during the short pause between two frames. The PPU drew the picture pixel by pixel, exactly when the TV needed it, and fetched the next tile's map entry and pattern just in time, into shift registers.

## The tile planes of the FSX

My previous FPGC versions had a simplified version of this, with a background that could scroll horizontally and a window plane on top for text. I kept the same idea, but redesigned it from scratch, and used the chance to add the things I missed. Compared with the NES:

| | NES | FSX |
| --- | --- | --- |
| Resolution | 256 × 240 | 320 × 240, shown on a 640 × 480 screen with every pixel doubled |
| Tiles | 8 × 8 pixels, 2 bits per pixel | the same |
| Pattern tables | 2 × 256 tiles | 2 × 256 tiles, chosen per layer |
| Background | 32 × 30 tiles | 64 × 64 tiles, scrolls in both directions and wraps around |
| Palette chosen per | 2 × 2 tiles | tile |
| Colours | 4 palettes of 3 colours from a fixed set of 64 | 16 palettes of 3 colours, from 256 colours that a program sets itself (24 bits each) |
| Window | none | 40 × 30 tiles on top of everything, without scrolling |
| CPU access | only between frames, through two registers | any time, every entry at its own address |

The window is a second map that does not scroll, drawn on top of everything else. It is perfect for a status bar or a text overlay on top of a scrolling game. In both maps, pixel value 0 is transparent, so whatever is behind it shows through. Behind everything is the backdrop: a single colour that a program chooses.

The colours go through two levels of palettes. A pixel's value (1 to 3) selects one of the three colour indexes of its tile's palette, and that index selects one of the 256 colours. For example, value 2 in palette 5 could be colour index 42, and colour 42 could be green. That sounds like a detour, but it is very useful: changing one entry in the colour table changes every tile that uses it, which is how old games did fades and animated water without touching a single tile.

For a program, each table is a memory in the GPU's address range, with one 32-bit word per entry: a word per map position, a word per row of a tile, and a word per palette. Each memory has its own slot of 16 KiB:

| Address | Memory |
| --- | --- |
| `0x05000000` | patterns: 2 tables of 256 tiles, a row of a tile per word |
| `0x05004000` | palettes: 16 for tiles, 16 for sprites |
| `0x05008000` | colours: 256 of 24 bits |
| `0x0500C000` | background tiles: 64 × 64 |
| `0x05010000` | background palettes: the palette of each of those tiles |
| `0x05014000` | window tiles: 40 × 30 |
| `0x05018000` | window palettes |
| `0x0501C000` | sprites (the topic of the next post) |

The tile and its palette are in two separate memories, so a program can change a tile without having to know its palette, and the other way around. With the tile at the same position in both memories, the palette of a map entry is always 16 KiB further than its tile.

To test all of this, I wrote a test pattern that uses every part of the FSX. The background is a grid, with a line at the top and on the left of every tile, so each tile of the map is visible. On top of the grid are the title, the 16 colours of the colour table, and the font, all made of tiles from the same pattern table: tile n is the character with ASCII code n, and a few tiles below 32 are the grid and the squares. The blue bar near the bottom is the window, and the small squares and characters on top of the grid are sprites, the topic of the next post.

![The FSX's test pattern: a grid of tiles with the title, the colours and the font on the background, a bar of the window, and sprites](/images/gpu-test-pattern.png "The FSX's test pattern: a grid of tiles with the title, the colours and the font on the background, a bar of the window, and sprites")

## Drawing a line at a time

Unlike the NES, the FSX does not have to draw a pixel at the exact moment the screen needs it. The FSX runs on the same 100 MHz clock as the CPU, while the screen takes a pixel at 25 MHz: there are 4 clock cycles per pixel. And because every pixel of the 320 × 240 picture is shown as a block of 2 × 2 pixels on the 640 × 480 screen, every line of the picture is shown on two lines of the screen. That gives 6,400 clock cycles per picture line.

So the FSX draws a whole line at a time. While a line is shown, the next line is drawn into a line buffer, a small memory of 320 pixels. There are two line buffers, and they swap at every line:

```text
                            +---------------+
memories ---> renderer ---> | line buffer A |  line k + 1, being drawn
                            +---------------+
                            +---------------+
                            | line buffer B | ---> colours ---> screen
                            +---------------+  line k, shown twice

for the next line, A and B swap
```

The renderer draws a line in layers, from back to front, just like a painter: first the background, then the sprites, then the window. Each layer simply writes its pixels over those of the layers before it, except where its pixel is transparent. For each tile of the background, the renderer reads the map entry (which tile and which palette), reads the row of the tile's pattern for this line, and writes its 8 pixels. That only takes a fraction of the time the line has.

This makes the design much simpler than the NES's, and it is only possible because the FPGA has much more memory and speed than the NES had. Each of the FSX's memories is a block RAM with two ports: one for the CPU, and one for the renderer. So the CPU can write any of them at any time, without waiting for a pause between frames.

## Scrolling

The background map of 64 × 64 tiles is a picture of 512 × 512 pixels, and the screen shows a part of 320 × 240 of it, starting at the position in the scroll registers. At the edges, it wraps around:

```text
+------------------------------------------------+
|                                                |
|     scroll (x, y)                              |
|          +-----------------------+             |
|          |                       |             |
|          |  the screen, 320×240  |             |
|          |                       |             |
|          +-----------------------+             |
|                                                |
+------------------------------------------------+
  the background, 512 × 512 pixels: 64 × 64 tiles
```

A game that scrolls to the right only has to write the next column of tiles just outside the screen before it comes into view, and can keep scrolling forever. Scrolling by a number of pixels that isn't a multiple of 8 shifts every tile a bit, so the leftmost tile is only partly on the screen. That is why the renderer draws 41 tiles per line instead of 40.

In the previous FPGC versions, I only managed horizontal scrolling. With the line-at-a-time renderer, vertical scrolling turned out to be easy: it only changes which row of the map and which row of the tiles a line is drawn from.

Below, the test pattern's background scrolls in a circle. The sprites and the window stay where they are, and on the top and left, the other side of the map comes into view.

![The background of the test pattern scrolling in a circle, under the sprites and the window](/images/gpu-scroll.gif "The background of the test pattern scrolling in a circle, under the sprites and the window")

The renderer takes the scroll registers at the start of every line. So a program that changes them while the frame is shown can make a split screen, with a status bar that stays in place above a scrolling level, or make every line wave a bit, like water.

## Hardware test

The pictures above are rendered by a simulation model, but of course the real test is on actual hardware, which you can see here:

![The test pattern on a monitor, with the FPGC board below it](/images/gpu-monitor-test-pattern.jpg "The test pattern on a monitor, with the FPGC board below it")

How the picture gets from the FSX to the monitor is the topic of another post.

## Simulation

![The renderer drawing a line in GTKWave](/images/sim-fsx-renderer.png "The renderer drawing a line in GTKWave")

Here you can see the renderer at the start of a line: for each tile it reads the map, then the pattern, and then writes 8 pixels into the line buffer.

## Next steps

The next post is about the second layer of the picture: sprites, and how the line buffers made it possible to drop the famous sprite limit of the NES.
