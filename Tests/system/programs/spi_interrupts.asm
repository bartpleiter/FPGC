; The SPI buses' interrupts: USB 1 (3), USB 2 (4) and Ethernet (5). The testbench
; pulls USB 2's interrupt pin low, and later USB 1's and Ethernet's together. The
; handler prints the interrupt's number, and disables that bus's interrupt, as the
; testbench holds the pin. After three, the program prints "!" and halts.
    jump Main
    jump Interrupt
Interrupt:
    readintid r5
    add r5 0x30 r1              ; the digit
    write 0xFFFF8000 r0 r1      ; TRANSMIT
    sub r5 3 r2
    shiftl r2 8 r2
    load32 0xFFFF8610 r1        ; USB 1's INTERRUPT
    add r1 r2 r1                ; the interrupt's bus
    write 0 r1 r0               ; disabled
    add r6 1 r6
    reti
Main:
    addr2reg Text r1
Next:
    readbu 0 r1 r2
    beq r2 r0 Enable
    write 0xFFFF8000 r0 r2
    add r1 1 r1
    jump Next
Enable:
    load 0 r6
    load 3 r7
    load 1 r1
    write 0xFFFF8610 r0 r1      ; USB 1's INTERRUPT
    write 0xFFFF8710 r0 r1      ; USB 2's
    write 0xFFFF8810 r0 r1      ; Ethernet's
    write 0xFFFFFF10 r0 r1      ; INT_ENABLE
Wait:
    bne r6 r7 Wait
    load 0x21 r1
    write 0xFFFF8000 r0 r1
    halt
Text:
    .ds "spi: "
