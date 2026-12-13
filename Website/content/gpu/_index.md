---
title: GPU (FSX)
weight: 7
---

The FSX (Frame Synthesizer) is the GPU of the FPGC. It draws a picture of 320 × 240 pixels from tiles and sprites, in the style of the NES, and sends it to a monitor over HDMI as 640 × 480 at 60 frames per second, with every pixel doubled. It runs on the same 100 MHz clock as the CPU, and the CPU can read and write all of its memories at any time.

The story of how it was designed is in the [GPU blog series](../blog/gpu-tile-rendering/index.md).

## Features

| Feature | FSX |
| --- | --- |
| Picture | 320 × 240 pixels, shown as 640 × 480 at 59.5 frames per second over HDMI (DVI signalling) |
| Tiles | 8 × 8 pixels, 2 bits per pixel, in 2 pattern tables of 256 tiles |
| Colours | 256 colours of 24 bits, chosen by a program, used through 16 palettes for the tiles and 16 for the sprites, each of 3 colours |
| Background | a map of 64 × 64 tiles, scrolled per pixel in both directions, wrapping around at the edges |
| Window | a map of 40 × 30 tiles on top of everything, which doesn't scroll |
| Sprites | 64, each 8 × 8 or 16 × 16, flipped in X and Y, in front of or behind the background, with no limit per line |
| Backdrop | one colour behind everything |
| Memories | eight, one word per entry, in the GPU region from `0x05000000`, read and written by the CPU at any time |
| Registers | the scroll, the layers, the backdrop, and a frame flag with interrupt 6, as device 10 |

The FSX draws its picture a line at a time, into one of two line buffers, while the other one is shown. A line is drawn in layers from back to front: the background (or the backdrop), then the sprites, then the window.

## Block diagram

```text
                 +-----------------------------------+
 bus (CPU) ----> | memories: patterns, palettes,     |
 via the bridge  | colours, maps, sprites            |
                 +-----------------------------------+
                         |                    | colours
                         v                    |
 registers ---> +----------+    +--------+    v
                | renderer |--->| line   |--> colour --> TMDS --> HDMI pins
 timing ------> +----------+    | buffers|    lookup     encoders
   |                            +--------+
   +--> frame flag, interrupt 6
```

| Part | What it does |
| --- | --- |
| memories | the tables of the picture: patterns, palettes, colours, the two maps (a tile and a palette per entry) and the sprites |
| timing | counts the pixels and lines of the 640 × 480 signal, starts the drawing of each line, and sets the frame flag |
| renderer | draws a line of colour indexes into a line buffer: the background, the sprites, the window |
| line buffers | two buffers of 320 entries: one being drawn, one being shown |
| colour lookup | turns the colour index of each shown pixel into its 24-bit colour |
| TMDS encoders and serializer | encode the colours and syncs as HDMI symbols, and send them on the pins at 250 Mbit/s per lane |

## Pages

| Page | For | What |
| --- | --- | --- |
| [Programming](programming.md) | programming | the memories and their entries, the registers, the frame interrupt, when changes show, and examples |
| [Interface](interface.md) | hardware | the ports of `fsx`, its clocks, the video timing and the HDMI pins |
| [Rendering](rendering.md) | RTL | the timing, the line buffers and the renderer: how a line is drawn, and how long it takes |
| [Video output](video-output.md) | RTL | from the line buffer to the pins: the colour lookup, TMDS and the serializer with its three clocks |

## Terms

| Term | Meaning |
| --- | --- |
| tile | a picture of 8 × 8 pixels with 2 bits per pixel: values 0 to 3, where 0 is transparent |
| pattern table | 256 tiles. The FSX has two, and each layer chooses one. |
| map | a grid of entries, each with a tile and a palette: the background's and the window's |
| palette | 3 colour indexes, for the pixel values 1, 2 and 3 |
| colour index | a number from 0 to 255 that selects one of the 256 colours |
| backdrop | the colour index shown where nothing else is drawn |
| layer | the background, the sprites or the window, each switched on or off |
| picture line | one of the 240 lines of the picture, shown on two output lines |
| output line | one of the 525 lines of the 640 × 480 signal, of which 480 are shown |

