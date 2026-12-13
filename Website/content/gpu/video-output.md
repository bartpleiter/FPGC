---
title: Video output
weight: 4
reader: rtl
---

How a shown pixel gets from the line buffer to the HDMI pins: the colour lookup, the TMDS encoders, and the serializer, which is the only part of the FSX on other clocks. How the line buffers are drawn is on the [Rendering](rendering.md) page.

```text
            clk (100 MHz)                    | clk_25    | clk_125
                                             |           |
line buffer -> colours -> rgb, syncs -> TMDS -> held -----> shift --> DDR
entry at x     memory     at the        x 3  |  symbols  |  registers  pins
                          pixel enable       |           |  x 4
```

## The colour of a pixel

At every pixel of the 640 × 480 signal, `fsx` reads the shown line buffer at `x`, and the colour index from that entry addresses the colours memory. Its 24-bit colour goes into `rgb` at the next pixel enable, together with the timing's `hsync`, `vsync` and `active` for the same pixel. From there on, these four hold for the 4 cycles of a pixel, and change only at a pixel enable.

So the colours are looked up while a pixel is shown, not while its line is drawn: a write to the colours memory shows from the next pixel. Everything else, the backdrop included, is fixed in the line buffer when the line is drawn.

## TMDS

Each lane has a `tmds_encoder`, which makes a 10-bit symbol from 8 bits of `rgb`, as the DVI 1.0 specification describes. It works in two steps:

1. Fewer transitions: every bit is XORed with the encoded bit before it, or XNORed when the data has more than four ones (or four, with bit 0 a 0). Bit 8 says which: 1 for XOR. This makes `q_m`, of 9 bits, and the number of ones in its lower 8.
2. The DC balance: `balance` is the number of ones minus the number of zeros sent so far. When the next symbol would make it larger in the same direction, the lower 8 bits of `q_m` are sent inverted, and bit 9 says so. The rules for when to invert, including the case that either is 0, are the specification's.

The first step is a long chain of XORs, and the second needs its result and the count of ones. Both in one cycle would be too slow for 100 MHz. But `rgb` holds for 4 cycles, so the first step goes into `q_m` and `q_m_ones` every cycle, and is ready a cycle after `rgb` changes. The second step uses them at the next pixel enable, and its symbol holds until the one after.

During the blanking (`active` 0), each lane sends one of four control symbols, and `balance` starts again at 0:

| Control bits | Symbol |
| --- | --- |
| 00 | `1101010100` |
| 01 | `0010101011` |
| 10 | `0101010100` |
| 11 | `1010101011` |

The red and green lanes send 00. The blue lane sends `vsync` and `hsync`, as bits 1 and 0.

## Three clocks

The symbols change once per 40 ns, and each lane sends 10 bits in that time: 250 Mbit/s. The serializer, `hdmi_serializer`, does that with two clocks from the PLL besides `clk`: 25 MHz and 125 MHz, with their rising edges together every 40 ns:

```text
time (ns)  0         10        20        30        40
clk        |         |         |         |         |
clk_125    |       |       |       |       |       |
           0       8       16      24      32      40
clk_25     |                                       |
```

- `held` takes the three symbols at every edge of `clk_25`. The symbols change at an edge of `clk`, and every edge of `clk_25` is one too, so this is a path of 10 ns, like any path on `clk`. `held` takes every symbol exactly once, whichever of the four edges of `clk` in a pixel it is.
- On `clk_125`, a counter counts from 0 to 4. At 0, the four shift registers (red, green, blue and the clock lane) take their symbols, the three from `held` and the clock lane's `0000011111`. At the other counts they shift 2 bits down. Every edge of `clk_25` is also an edge of `clk_125`, so `held` to a shift register is a path of 8 ns. `held` doesn't change during the 40 ns, so it doesn't matter which edge of `clk_125` loads it.
- Going straight from `clk` to `clk_125` wouldn't work: their closest edges are only 2 ns apart, at 30 and 32 ns.

So Quartus times both crossings as ordinary paths, and there are no synchronizers. The counter has no reset: it starts at 0 at configuration and counts on.

## The pins

Each lane gives two bits per cycle of `clk_125`: bit 0 of its shift register while `clk_125` is high, and bit 1 while it's low. An `altddio_out` makes that: a DDR register inside each pin, for 8 pins. The N pin of a lane gets the inverted bits, from its own DDR register, so the two pins of a pair always change at the same moment. A symbol is sent from bit 0 to bit 9, so the clock lane is high for the first half of each pixel.

The pins have no output delay constraints: the SDC sets a false path to them. A monitor finds the bit timing of each lane by itself, from the transitions of the symbols, so it only needs the lanes to be close together compared with a pixel, and DDR registers in the pins give that without constraints.

## Design rules

- `rgb`, `hsync`, `vsync` and `active` change only at a pixel enable. The encoders' first step relies on its input holding for more than a cycle before the next pixel enable.
- Nothing crosses from `clk` to the other clocks except through `held`, and the three clocks must come from the same PLL, in phase.
- Every output pin comes straight from a DDR register in the pin, with no logic after it.
