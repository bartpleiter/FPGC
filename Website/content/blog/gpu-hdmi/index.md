---
title: GPU part 3 - HDMI
date: 2026-11-30T03:00:00
authors:
  - name: Bart Pleiter
    link: https://github.com/bartpleiter
tags: [GPU]
---

In the previous two posts, the FSX drew its picture into line buffers: tiles, sprites and a window, one line ahead. This post is about the last step: getting that picture onto a monitor. That means the video timing that every monitor expects, the encoding that HDMI uses on its wires, and sending 250 million bits per second per wire from an FPGA whose logic runs at 100 MHz.

<!--more-->

## Video timing

A monitor receives its picture as a stream of pixels, line by line, from top to bottom, at a fixed rate. Between the lines, and between the frames, there are pauses without picture: the blanking. They come from the time of CRT monitors, where the electron beam needed time to move back to the left side of the screen after each line, and back to the top after each frame. Two sync pulses in the blanking tell the monitor where a line and a frame start. Digital monitors don't need the pauses anymore, but the standards kept them, and HDMI uses them to send other data, like audio. Still, with an HDMI to VGA adapter, I can easily display the FSX's picture on an old CRT monitor, which fits the vibe of the FPGC better than a modern 4k monitor.

The FSX sends 640 × 480 at 60 frames per second, the oldest and most widely supported resolution. Per line and per frame, it looks like this:

| | Shown | Front porch | Sync pulse | Back porch | Total |
| --- | --- | --- | --- | --- | --- |
| Pixels of a line | 640 | 16 | 96 | 48 | 800 |
| Lines of a frame | 480 | 10 | 2 | 33 | 525 |

```text
 0                        639      799
+---------------------------+--------+  0
|                           |        |
|   shown: 640 x 480        | h blank|
|   (the 320 x 240 picture, |        |
|    every pixel doubled)   |        |
|                           |        |
+---------------------------+--------+  479
|        v blank            |        |
+---------------------------+--------+  524
```

So a frame is 800 × 525 pixels, of which only 640 × 480 are shown. The standard pixel clock is 25.175 MHz. The FSX uses 25 MHz (since that is nicely divisible from 100 MHz), a quarter of its 100 MHz clock, which gives 59.5 frames per second instead of 59.94. Every monitor I have tried accepts that luckily.

The FSX's timing counts the shown pixels and lines first, and then the blanking, as in the table. Then pixel (x, y) of the picture is simply at counter (2x, 2y), and the line buffer of a line is read at the right moment without any offsets to tune.

## HDMI and DVI

HDMI sends the picture over four pairs of wires: one for each of red, green and blue, and one with a clock. It is built on DVI, the digital connector of the monitors from around 2000, and every HDMI monitor also accepts a plain DVI signal. HDMI adds extra data in the blanking, like audio, which the FSX doesn't need. So the FSX actually sends DVI, through an HDMI connector, just like my previous FPGC versions did.

Each of the three colour lanes sends 10 bits per pixel, so at 25 million pixels per second, each lane sends 250 million bits per second. The clock lane sends the pixel clock, and the monitor uses it to find the bits on the other lanes.

## TMDS

The 8 bits of a colour aren't sent as they are, but encoded into a symbol of 10 bits, called TMDS (transition-minimized differential signaling). The encoding has two steps.

The first step minimizes the transitions: the number of times the line changes from 0 to 1 or back. Fewer transitions means less interference, and it also makes data easy to tell apart from the control symbols of the blanking, which have many. Each bit is replaced by itself XORed with the encoded bit before it, or XNORed, whichever gives fewer transitions, and a 9th bit says which one was used. For example, the byte `01010101` changes at every bit. Sent with the lowest bit first, it becomes:

```text
data, lowest bit first:      1 0 1 0 1 0 1 0         7 transitions
XORed with the bit before:   1 1 0 0 1 1 0 0  1      3 transitions, and bit 8: XOR
```

The second step keeps the DC balance: over time, a lane should send as many ones as zeros, so its average level stays in the middle, which helps the receiver tell ones from zeros at this speed. The encoder keeps count of the ones minus the zeros it sent so far. When the next symbol would make that worse, it inverts the 8 bits, and a 10th bit says it did. A line of black pixels (all zeros), for example, alternates between two symbols:

```text
0 0 0 0 0 0 0 0 1 0      1 one: 8 more zeros than ones
1 1 1 1 1 1 1 1 1 1      10 ones: the bits inverted, which makes up for it
```

During the blanking, the lanes send one of four fixed control symbols instead, which carry the two sync signals on the blue lane. These symbols have many transitions, which no data symbol has, so the monitor can use them to find where each symbol starts.

The FSX encodes each lane in its 100 MHz clock domain, from the colour that the display reads from the line buffer. A pixel takes 4 cycles at 100 MHz, so the encoder is split into two steps, one cycle each, to keep every path short enough.

This all probably sounded quite complex and over engineered, but sadly it is needed for DVI/HDMI signaling to work. This actually becomes a must on high resolution signals like 4k 60 Hz, where the clock speeds are so high that without this you would start to need extremely short cables. I am pretty sure none of this is physically needed for a simple 480p signal. Alternatively, I could have gone for VGA, but then I cannot use small HDMI displays anymore to make a compact setup. On the other hand, I could have driven a display panel directly, but then I cannot attach the FPGC to a big screen anymore if I wanted to. HDMI ended up like a fine compromise since all this TMDS encoding is online available as verilog modules.

## 250 Mbit/s from an FPGA

250 million bits per second is faster than any logic in this FPGA can run. Luckily, the FPGA's pins have DDR output registers: a register in the pin that sends one bit while its clock is high, and another while it is low. With a clock of 125 MHz, that is 2 bits per cycle, 250 Mbit/s. Per lane, a shift register is loaded with a symbol of 10 bits every 5 cycles, and gives 2 bits to the pin per cycle, lowest bit first. The clock lane works the same way, with the fixed symbol `0000011111`: high for the first half of each pixel, low for the second.

HDMI's pairs are differential: the two wires of a pair always have opposite levels, and the receiver looks at the difference. On the FPGC board, each pair is connected to two normal 3.3 V pins of the FPGA. So the FPGA sends each bit on one pin and its inverse on the other, each from its own DDR register, so both change at the same moment. The only hardware I use on the PCB between the FPGA and the HDMI connector are some decoupling capacitors and tvs diodes. From some tests this works fine for the displays I tested on. Note that in contrast to Xilinx FPGAs, the Intel/Altera FPGAs I use do not have dedicated TMDS output buffers, so this approach is necessary.

## Three clocks

That gives the FSX three clocks: 100 MHz for everything else, 125 MHz for the shift registers, and 25 MHz in between. Passing data from one clock to another is usually where FPGA designs get into trouble: the edges of the two clocks can come at any distance from each other, and a register that samples a signal just as it changes can end up in a broken state. The usual fix is a synchronizer, a few registers that give the signal time to settle, but that only works for single bits, not for 30 bits of symbols that must arrive together.

Here, all three clocks come from the same PLL, so their edges have a fixed relation: they line up exactly every 40 ns, once per pixel:

```text
time (ns)  0         10        20        30        40
100 MHz    |         |         |         |         |
125 MHz    |       |       |       |       |       |
           0       8       16      24      32      40
25 MHz     |                                       |
```

The symbols change at a 100 MHz edge once per 40 ns. A register on the 25 MHz clock takes them: every 25 MHz edge is also a 100 MHz edge, so the symbols have had at least 10 ns to arrive, like any normal path within one clock. From there, the 125 MHz shift registers take them every 5th cycle, and every 25 MHz edge is also a 125 MHz edge, so that path has 8 ns. Directly from 100 MHz to 125 MHz would not work: the closest pair of edges is only 2 ns apart, at 30 and 32 ns. With the register at 25 MHz in between, Quartus checks both paths as ordinary paths, and no synchronizer is needed.

In my previous designs of the FPGC, the GPU was only addressed by the CPU via its block RAM, which can be configured to be a dual port dual clock memory, solving this problem too. That way you can even run the GPU at any clock speed you want to match the display pixel clock timing exactly. However, for register and interrupt signals, the approach I am now taking makes that part of the design much simpler.

## Simulation

If you want to see how this looks like in simulation, please look at the bottom section of the GTKWave screenshots of the previous two blog posts.

## Next steps

Most of the core parts of the FPGC have now been implemented. In the background, I have been working on an interesting C compiler project. Perhaps the next blog post will be about that.
