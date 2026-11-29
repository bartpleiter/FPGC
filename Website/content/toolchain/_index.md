---
title: Toolchain
weight: 7
---

The tools that turn source code into programs for the FPGC. They run on a PC.

| Page | For | What |
| --- | --- | --- |
| [Assembly language](assembly.md) | programming | the language of B32P4 programs: lines, operands, labels, data, constants, and how functions are called |
| [Assembler](assembler.md) | programming | `b32asm`: how to run it, its errors, and how it turns the language into words in two passes |
| [C compiler](c.md) | programming | `cproc` + QBE retargeted to B32P4, and `fpgc c build` to compile a C file |
| [Programming the FPGC](programming.md) | programming | the two ways to put a program on the FPGC, over the UART or into the flash, and `uartload`, the tool for both |

Each Python tool is its own project in `Toolchain/`, with a README and tests, and can be installed without the rest of the repository. `cproc` and QBE are C projects with their own Makefiles, built by `fpgc c`.
