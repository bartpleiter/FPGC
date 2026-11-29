; A program for flash 1: prints a line and halts, so it runs once after each reset
; with the leftmost DIP switch on.

.equ UART_TRANSMIT 0xFFFF8000

    addr2reg Text r1
Next:
    readbu 0 r1 r2
    beq r2 r0 Done
    write UART_TRANSMIT r0 r2
    add r1 1 r1
    jump Next
Done:
    halt
Text:
    .ds "hello from the flash\r\n"
