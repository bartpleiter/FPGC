.equ UART 0xFFFF8000
.equ SMALL -5
.equ Alias UART
Main:
    load32 UART r1
    add r0 SMALL r2
    load32 Alias r3
    addr2reg Far r4
    addr2reg Main r5
    jump Main
    beq r1 r2 Main
    bne r1 r2 Far
    savpc r6
    halt
Far:
    .dw Main Far UART
