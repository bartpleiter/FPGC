# b32emu

A fast emulator of B32P4, the CPU of the [FPGC](https://fpgc.bartpleiter.com), in C: about 200 million instructions per second. It runs software that takes too many instructions for [b32sim](../b32sim), such as C programs, and it can count cycles with a model of the caches and the SDRAM. b32sim stays the reference model.

```bash
make -C Tools/b32emu
Tools/b32emu/b32emu --rom rom.bin --sdram program.bin --devices --boot-rom-ends --uart-output out.txt
```

It starts at the boot ROM's address with `--rom`. With `--sdram`, the program is in the SDRAM at 0, and the ROM jumps to it. `--boot-rom-ends` ends the run when the program returns to the boot ROM. `--devices` adds the UART, the timer, the cycle counter and the board register, and `--cycles` counts cycles. At the end, it prints the registers and the number of instructions.

`fpgc c run program.c` does all of this for a C program.
