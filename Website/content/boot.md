---
title: Boot ROM
weight: 4
reader: programming
---

The boot ROM is the program that runs after every reset. It shows what went wrong before the reset, and then loads a program into SDRAM and runs it: from flash 1 when the leftmost DIP switch is on, and otherwise from the PC over the [UART](io/uart.md). A program that's done jumps back to it, so the next program can be loaded without a reset.

Its source is `Software/boot/boot.asm`, and it's in the 4 KiB ROM at `0x04000000`.

## After a reset

1. Interrupts off: `INT_ENABLE` is 0, the UART's interrupt is disabled, the timer is stopped, with its interrupt disabled and its flag cleared, and every SPI bus is deselected, with its interrupt disabled. `PC_BACKUP` and `SP` are set to 0, so the stack is empty. The FSX's registers are set to 0 (nothing drawn but the backdrop, colour 0, and its interrupt disabled), and all eight of its memories are cleared, which takes about 1.7 ms: the screen is black. So a program that jumped back can't leave anything running into the next one. Only `INTID`, the number of the last interrupt, keeps its value until a reset.
2. It prints the error register, and then clears it:

   ```text
   boot: err 00000000 pc 00000000
   ```

   The first number is `ERR_STATUS`, the second `ERR_PC`. After a crash and a reset, they tell what went wrong and where (see the [instruction set](cpu/isa.md)).
3. With the leftmost DIP switch on, it loads the program in flash 1 and runs it (see [booting from flash](#booting-from-flash)). If the flash has no valid program, it goes on with the next step.
4. It prints `boot: ready`, and waits for a command over the UART.

The same happens when a program jumps to `0x04000000`. So a program from the flash that jumps back runs again, from the flash, as long as the switch is on.

## Loading a program

The PC sends nothing before `boot: ready`. Then it sends one command:

| Bytes | What |
| --- | --- |
| 1 | `L` (`0x4C`) |
| 4 | the length of the program in bytes: a multiple of 4, at most 64 MiB |
| the length | the program, as it goes into SDRAM from address `0x0` |
| 4 | the CRC-32 of the program |

Each number is sent lowest byte first. Other bytes than `L` are ignored while the boot ROM waits for a command.

The boot ROM writes the program to SDRAM from address `0x0`, and computes the CRC-32 while it receives. Then it answers with a line:

| Answer | Then |
| --- | --- |
| `boot: ok <crc>` | the program is whole: `ccache`, and a jump to `0x0` |
| `boot: bad <crc>` | the CRCs differ: `boot: ready` again |
| `boot: bad length` | the length isn't a multiple of 4, or is more than 64 MiB: `boot: ready` again |

The `<crc>` is the one the boot ROM computed, in hex. If the board gets fewer bytes than the length, it keeps waiting for them. The PC then resets the board and tries again.

- At 1 Mbaud, a program loads at 100,000 bytes per second: 1 KiB in about 10 ms. The boot ROM handles each byte well within the 1,000 cycles that a byte takes on the line, so the PC sends the whole program without pauses.
- Everything the board sends is lines of text, ending with `\r\n`. What the PC sends is binary.
- [uartload](toolchain/programming.md) does all of this on the PC: it resets the board, waits for `boot: ready`, sends the program, and tries up to 3 times. Then it shows what the program sends, until the program is back in the boot ROM.

## Booting from flash

With the leftmost DIP switch on (it reads 0 in bit 3 of the board register's SWITCHES), the boot ROM reads flash 1 from address `0x0`, with Read Data (03h) at 50 MHz:

| Bytes | What |
| --- | --- |
| 4 | the length of the program in bytes: a multiple of 4, at most 16 MiB minus 8 |
| the length | the program, as it goes into SDRAM from address `0x0` |
| 4 | the CRC-32 of the program |

That's the load command over the UART without its `L`. The boot ROM computes the CRC-32 while it reads, and answers with a line:

| Answer | Then |
| --- | --- |
| `boot: flash ok <crc>` | the program is whole: `ccache`, and a jump to `0x0` |
| `boot: flash bad <crc>` | the CRCs differ: `boot: ready`, the UART |
| `boot: flash bad length` | the length isn't a multiple of 4, or is more than 16 MiB minus 8, as in an erased flash, which reads `FFFFFFFF`: `boot: ready`, the UART |

- The boot ROM computes the CRC one bit at a time, which takes about 0.4 s per MiB. Reading the flash takes about 0.17 s per MiB.
- With the switch on, a program from the flash runs after every reset, so [uartload](toolchain/programming.md) can't load a program: it says so, and the switch has to be turned off first.

## Writing the flash

The flash writer, `Software/programs/flash_writer.asm`, is a program that the boot ROM loads over the UART. It prints `flash: ready`, and receives a program with the same command and answers as the boot ROM (`flash: ok <crc>`, `flash: bad <crc>`, `flash: bad length`). Then it:

1. erases the 64 KiB blocks of flash 1 that the length, the program and the CRC need
2. programs them, a page of 256 bytes at a time
3. reads them back with Fast Read Quad Output (6Bh), and compares every word with what it received
4. prints `flash: written <crc>`, or `flash: verify bad <n>` with the number of wrong words, and jumps back to the boot ROM

Erasing and programming are set by the flash itself: a block takes about 0.15 s to erase, a page about 0.4 ms to program. `uartload flash_writer.bin --send program.bin` does all of it from the PC (see [Programming the FPGC](toolchain/programming.md#writing-a-program-into-the-flash)).

## What a program can expect, and must do

- It starts at `0x0`, with interrupts disabled, the UART's interrupt disabled, the timer stopped, `PC_BACKUP` 0 and an empty stack. Registers `r1`–`r15` are undefined. Every SPI bus is deselected, with its interrupt disabled. The FSX's registers and memories are all 0, and the screen is black.
- SDRAM holds the program from `0x0`. The rest of SDRAM is undefined.
- If it uses interrupts, it needs a handler at `0x4`, and enables interrupts itself once the handler is ready (see the [programming notes](cpu/programming.md#interrupts)).
- When it's done, it jumps back with `jump 0x04000000`. The boot ROM then starts from the top, prints the error register, and loads the next program. Or it stops with `halt`.

A hello world (the [assembly language](toolchain/assembly.md) page explains it line by line):

```text
.equ UART_TRANSMIT 0xFFFF8000
.equ BOOT_ROM 0x04000000

    addr2reg Text r1
Next:
    readbu 0 r1 r2              ; the next character
    beq r2 r0 Done
    write UART_TRANSMIT r0 r2
    add r1 1 r1
    jump Next
Done:
    jump BOOT_ROM
Text:
    .ds "hello, world\r\n"
```

`Software/programs/` has this one as `hello.asm`, a memory test, `memtest.asm`, which tests the SDRAM behind it with three patterns and prints each error, the flash writer, `flash_writer.asm`, and a demo of the [GPU](gpu/_index.md), `scroll_demo.asm`, which draws a test pattern and scrolls its background in a circle until a reset.
