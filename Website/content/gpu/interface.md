---
title: Interface
weight: 2
reader: hardware
---

The ports of `fsx`, the top-level module of the GPU, and what the logic on the other side must do. In the FPGC, the [device bridge](../io/bridge.md) connects the memory and register ports to the CPU's bus, and `fpgc` connects the clocks and the HDMI pins.

```text
                  +------------------------------+
 clk, clk_25, --> |                              |
 clk_125, reset   |             fsx              |
                  |                              |
 memory port <--> | mem_addr, mem_write,         | --> hdmi_p[3:0]
                  | mem_write_data, mem_read_word|     hdmi_n[3:0]
 registers   <--> | set_*, clear_frame,          |
                  | configure, data; the values  |
                  |                              | --> irq
                  +------------------------------+
```

## Clocks and reset

| Port | Dir | What |
| --- | --- | --- |
| `clk` | in | the 100 MHz clock: everything but the serializer runs on it |
| `clk_25` | in | 25 MHz, in phase with `clk` |
| `clk_125` | in | 125 MHz, in phase with `clk` |
| `reset` | in | synchronous, 1 to reset, on `clk` |

The three clocks must come from the same PLL, with their rising edges together once every 40 ns: every edge of `clk_25` is also an edge of `clk` and of `clk_125`. The FSX relies on that to take its symbols from one clock to the next without synchronizers (see [Video output](video-output.md#three-clocks)). The FPGC's PLL makes all three (see [System](../system.md#clock)).

A reset clears the registers, stops the drawing of a line, and starts the video timing at output line 522, so the first frame after a reset is complete. It doesn't clear the memories, which keep their contents. The serializer has no reset: it starts at configuration and runs freely.

## Memory port

| Port | Dir | What |
| --- | --- | --- |
| `mem_addr[14:0]` | in | the word address within the eight memories: bits [16:2] of the byte address. Bits [14:12] select the memory, bits [11:0] the entry. |
| `mem_write` | in | 1 to write `mem_write_data` at `mem_addr`, at this edge of `clk` |
| `mem_write_data[31:0]` | in | the word to write. Each memory keeps only its own bits. |
| `mem_read_word[31:0]` | out | the word at the `mem_addr` of the cycle before, with 0 in the bits the memory doesn't keep |

The port has no request: a write happens in the cycle that `mem_write` is 1, and the word of any address comes a cycle after it. After a write, the next cycle gives the new word. The memories and the bits they keep are on the [Programming](programming.md#the-memories) page.

```text
cycle            1        2        3
mem_addr         A        B        B
mem_write        1        0        0
mem_write_data   w        -        -
mem_read_word    -        w        word at B
```

In the FPGC, the device bridge writes in the cycle of the bus request, and answers a read a cycle later, as for the ROM.

## Register ports

| Port | Dir | What |
| --- | --- | --- |
| `set_scroll_x`, `set_scroll_y`, `set_layers`, `set_backdrop` | in | 1 for one cycle: the register takes `data` |
| `configure` | in | 1 for one cycle: the interrupt enable takes `data[0]` |
| `clear_frame` | in | 1 for one cycle: clears the frame flag |
| `data[8:0]` | in | the value for a `set_*` or `configure` |
| `scroll_x[8:0]`, `scroll_y[8:0]` | out | the scroll registers |
| `layers[6:0]` | out | the LAYERS register: bits [2:0] and [6:4], bit 3 always 0 |
| `backdrop[7:0]` | out | the backdrop's colour index |
| `frame_done` | out | the frame flag |
| `irq_enable` | out | the interrupt enable |
| `irq` | out | `frame_done` and `irq_enable`, to the CPU's interrupt 6 |

A register changes at the edge where its strobe is 1. The frame flag becomes 1 at the start of output line 480, and stays 1 until `clear_frame`. If both come in the same cycle, the flag stays 1, so a frame is never missed.

## Video timing

The FSX sends the standard 640 × 480 signal, with a pixel clock of 25 MHz (a quarter of `clk`) instead of the standard 25.175 MHz. That gives 59.5 frames per second, which monitors accept.

| | Shown | Front porch | Sync pulse | Back porch | Total |
| --- | --- | --- | --- | --- | --- |
| Pixels of a line | 640 | 16 | 96 | 48 | 800 |
| Lines of a frame | 480 | 10 | 2 | 33 | 525 |

- Both sync pulses are low during the pulse.
- A line takes 800 × 4 = 3,200 cycles of `clk`, and a frame 1,680,000.
- Picture pixel (x, y) is shown on output pixels 2x and 2x + 1 of output lines 2y and 2y + 1.

## HDMI pins

| Port | Dir | What |
| --- | --- | --- |
| `hdmi_p[3:0]` | out | the P pins of the clock, red, green and blue lanes (bit 3 to 0) |
| `hdmi_n[3:0]` | out | the N pins: always the inverse of the P pins |

The FSX sends DVI 1.0 over the HDMI connector: TMDS symbols of 10 bits on the three colour lanes, the syncs in the control symbols of the blue lane, and no audio or other HDMI data. Each lane sends 250 Mbit/s, the lowest bit of a symbol first. The clock lane sends `0000011111` in the same way, which is the 25 MHz pixel clock: high for the first half of each pixel.

The pins come from DDR output registers inside the FPGA's pins, so every pin changes at the same moment, on `clk_125`. They're driven as single-ended 3.3 V pins, one pin per wire of a pair, as the FPGC's board connects them:

| Lane | `hdmi_p`, `hdmi_n` bit | FPGC pins (P, N) |
| --- | --- | --- |
| clock | 3 | `HDMI_CLK_P` B2, `HDMI_CLK_N` B1 |
| red (D2) | 2 | `HDMI_D2_P` F2, `HDMI_D2_N` F1 |
| green (D1) | 1 | `HDMI_D1_P` E4, `HDMI_D1_N` E3 |
| blue (D0) | 0 | `HDMI_D0_P` C2, `HDMI_D0_N` C1 |

The pins have no timing constraints: a monitor finds the bit timing of each lane by itself, so the skew between the pins only has to be small compared with a pixel (40 ns).
