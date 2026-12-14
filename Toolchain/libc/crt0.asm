; The start of a C program: the stack at the top of the SDRAM, then __b32_start, which
; calls main and exit. A program ends by returning to the boot ROM, as the assembly
; programs do, with its status in r1.
.equ BOOT_ROM 0x04000000

    .text crt0 ; the first text section: b32ld --gc-sections roots here
    load32 0x04000000 r13
    or r0 r0 r14
    or r0 r0 r8
    or r0 r0 r9
    or r0 r0 r10
    or r0 r0 r11
    savpc 8 r15
    jump C___b32_start
    jump BOOT_ROM
    .text __b32_exit
    .global C___b32_exit
C___b32_exit:
    or r4 r0 r1
    jump BOOT_ROM
