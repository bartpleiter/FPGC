---
title: System
weight: 5
reader: hardware
---

The top level of the FPGC, `fpgc`: the CPU, the boot ROM, the [device bridge](io/bridge.md) and the [SDRAM controller](sdram.md) on the board, with the clock, the reset and the LEDs.

```text
               ROM fetch port   +---------------+
         +--------------------> |      rom      |
         |                      +---------------+
         |                              ^
         |                              | data reads
   +-----------+       bus      +---------------+
   |   b32p4   | -------------> | device_bridge | <--> UART, user LED, switches,
   |           | <------------- |               |      six SPI buses, the FSX
   +-----------+   interrupts   +---------------+
         |
         | SDRAM line port
         v
+------------------+
| sdram_controller | <--> SDRAM
+------------------+
```

The CPU reaches everything through its four connections (see [CPU interface](cpu/interface.md)):

| Connection | What goes over it |
| --- | --- |
| ROM fetch port | the instructions from the ROM, which the CPU runs after a reset |
| SDRAM line port | the caches' line reads and writes, for the 64 MiB of SDRAM at address 0 |
| bus | the other reads and writes, except those of the CPU's own registers: data from the ROM, and the device registers |
| interrupts | six lines: the timer, the UART, the USB 1, USB 2 and Ethernet buses, and the FSX's frame |

The [FSX](gpu/_index.md), the GPU, is inside the device bridge, and drives the HDMI pins. Every module runs on the 100 MHz clock from the PLL, except the last part of the GPU's HDMI output, and has the one reset: see [Clock](#clock) and [Reset](#reset).

## Clock

The board's 50 MHz oscillator, on pin T2, goes into the PLL, which makes the 100 MHz clock of the whole design. A second output of the PLL makes the SDRAM's clock: also 100 MHz, but 7.81 ns later, on the `SDRAM_CLK` pin (see [SDRAM controller](sdram.md#pin-timing)). Two more outputs make 25 and 125 MHz for HDMI, in phase with the 100 MHz clock: only the last part of the GPU's HDMI output uses them.

The PLL is placed at PLL 2, whose dedicated output reaches the `SDRAM_CLK` pin. The oscillator's pin isn't a dedicated input of PLL 2, so the input reaches it through ordinary routing. That shifts all of the PLL's outputs together, and doesn't change the timing between them.

## Reset

One reset, `reset`, for the whole design, from three sources:

| Source | Pins | Resets while |
| --- | --- | --- |
| the PLL | its `locked` output | the PLL isn't locked, after configuration or when its input clock is lost |
| the button | `reset_n` (Y2) | the button is pressed |
| the PC | `uart_rts_n` (A6), `uart_dtr_n` (B6) | RTS# is low and DTR# is high, once that has lasted 1 ms |

- Every source goes through a synchronizer, and the reset is a register: the reset is fully synchronous. Its registers start at reset after the FPGA's configuration, so the design is in reset from the start.
- The reset ends a few cycles after the last source ends. Every register with a reset gets it on a clock edge.
- Opening a serial port on the PC sets RTS and DTR together, and closing it releases both together, so neither is a reset. Only a program that sets RTS without DTR on purpose resets the board, such as [uartload](toolchain/programming.md) before every load, or `fpgc board console --reset`. The 1 ms filters out the moment between the two lines' changes, when they are briefly in the reset combination.

## Boot ROM

4 KiB with two read ports: one for the CPU's instruction fetches, and one for data reads through the device bridge. Its contents come from `Software/boot/boot.asm`, assembled into a hex file when the design is built. The CPU starts at its first word, `0x04000000`, after every reset.

The program quiets the devices, prints the error register and `boot: ready` over the UART, and then loads programs into SDRAM and runs them: see [Boot ROM](boot.md).

## LEDs

| LED | Pin | Shows |
| --- | --- | --- |
| user | W1 | the board register's LED, written by software |
| UART rx | W2 | activity on the UART's receive line |
| UART tx | Y1 | activity on the UART's transmit line |
| flash | U2 | activity on flash 1, flash 2 or the SD card |
| USB | V1 | activity on USB 1 or USB 2 |
| Ethernet | V2 | activity on the Ethernet chip |
| GPU | U1 | the CPU writing the GPU's memories or registers |

Software only controls the user LED. The others show what the hardware does, through `activity_leds`:

- Activity is a level that's 1 while the hardware does something with the outside world. For a UART line, that's the line being low, which it is during every start bit and every 0 bit. For an SPI device, it's the device being selected (its CS# low). For the GPU, it's a cycle in which the CPU writes one of the FSX's memories or registers, so the boot ROM's clear makes it light at every boot.
- Every 2^23 cycles (about 84 ms), a tick ends a period. An LED that's off turns on for the next period if there was activity in the last one. An LED that's on turns off for the next period.
- So a single event of one cycle gives a flash of one period, and continuous activity blinks at about 6 Hz.

```text
tick period          1      2      3      4      5      6      7
activity             x      -      -      x x x  x x x  x x x  -
LED                  off    on     off    off    on     off    on
```

## Pins

The top level has every pin of the board, 169 of them, as 3.3-V LVTTL. Pins that aren't used yet are held in a state that's safe for the chip on them:

| Chip | State |
| --- | --- |
| SRAM | deselected (CS# high), no read or write (OE# and WE# high), data lines not driven |
| audio DAC | 0 |
| display and GPIO headers | inputs |

Pins on no net at all are inputs with a weak pull-up.

## Timing

The SDC constrains the 50 MHz clock, and the PLL's clocks follow from it. The asynchronous inputs (the button, the UART's lines, the DIP switches, the interrupt pins of the USB and Ethernet chips) and the slow outputs (the UART's transmit line, the LEDs) aren't timed: each goes through a synchronizer, or changes far slower than the clock.

The SDRAM's pins are timed against the SDRAM's clock, with the delays of the chips and the board's traces. See [SDRAM controller](sdram.md#pin-timing).

The SPI buses' pins are timed the same way, against each bus's clock pin, which is a register that changes every 1, 2 or 4 cycles. A device changes its bit at the falling edge, and the FPGA takes it one cycle after the rising edge, and the SDC tells the timing analysis so. At 50 MHz, the rising edge comes only 10 ns after the falling edge, which is too early for the flash's bit to arrive in the slow corner; one cycle later, it has arrived with time to spare. The delays come from the datasheets and the board's traces (16 to 65 mm).

MOSI only changes at a falling edge, half a period from any rising edge, which the timing analysis can't know, so its hold isn't checked. The chip selects change only between transfers.

## Building and programming

| Command | What |
| --- | --- |
| `fpgc system build` | assembles the boot ROM, generates the Quartus project, compiles it, and reports the timing at every corner, with the SDRAM's and the SPI buses' pins on their own. With `--seeds 10`, it compiles 10 seeds, to really make sure the timing is met and will not fail after a random other unrelated seed. |
| `fpgc board program` | programs the FPGA over JTAG. The board's configuration flash isn't changed, so the design is gone after a power cycle. With `--config-flash`, it writes the design into the configuration flash instead (as a `.jic`), so it loads at every power-on. |
| `fpgc board flash <program.asm>` | writes a program into flash 1 with the [flash writer](boot.md#writing-the-flash), for the boot ROM to load when the leftmost DIP switch is on |
| `fpgc board console` | shows what the board sends, and sends each typed line. With `--reset`, it resets the board first. |
| `fpgc board run <program.asm>` | assembles a program, loads it into SDRAM with [uartload](toolchain/programming.md) and runs it, and shows what it sends until it's back in the boot ROM |
| `fpgc board test` | runs tests on the board |
## Modules

The files are in `Hardware/system/`.

| File | What it is |
| --- | --- |
| `fpgc.v` | the top level |
| `system_pll.v` | the PLL |
| `reset_control.v` | the reset from the PLL, the button and the PC |
| `activity_leds.v` | the activity LEDs |
| `rom.v` | the boot ROM |
| `pins.qsf` | the pins, and the PLL's place |
| `fpgc.sdc` | the timing constraints |
