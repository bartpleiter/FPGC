; The interrupts of the SPI devices on the board, loaded by the boot ROM. Each device
; is made to pull its interrupt pin, with its bus's interrupt enabled. The handler
; writes the interrupt's number to Got and disables that bus's interrupt. The program
; then reads why the device interrupted, which also releases the pin, and prints a line
; per device:
;
;   usb1 int 00000003 status 00000015 pin 00000000
;   usb2 int 00000004 status 00000015 pin 00000000
;   eth int 00000005 eir 00000020 pin 00000000
;
; The CH376s, each with a USB device in its port, are reset, put in host mode with a
; reset of the USB bus, and then in host mode with SOFs: the device connects again,
; which gives USB_INT_CONNECT (15h), read with GET_STATUS. The ENC28J60 copies 16 bytes
; of its buffer with its DMA, with the DMA interrupt enabled: DMAIF (20h) in EIR. "int"
; is 0 when no interrupt came within a second, and "pin" is STATUS afterwards.
;
; Registers: r10 the bus. The device functions are called with r14, Wait, Delay,
; WaitGot and Field with r15, and PrintText and PrintHex with r13.

.equ UART_TRANSMIT 0xFFFF8000
.equ INT_ENABLE 0xFFFFFF10
.equ USB1 0xFFFF8600
.equ USB2 0xFFFF8700
.equ ETH 0xFFFF8800
.equ USB1_INTERRUPT 0xFFFF8610
.equ BOOT_ROM 0x04000000
.equ BYTE 0
.equ CONTROL 8
.equ STATUS 12
.equ INTERRUPT 16
.equ MS_1 25_000                 ; iterations of Wait: 1 ms
.equ MS_50 1_250_000
.equ MS_100 2_500_000
.equ SECOND 25_000_000

    jump Main
    jump Interrupt              ; address 0x4

Interrupt:
    push r1
    push r2
    readintid r1
    addr2reg Got r2
    write 0 r2 r1
    sub r1 3 r1                 ; the bus after USB 1
    shiftl r1 8 r1
    load32 USB1_INTERRUPT r2
    add r2 r1 r2
    write 0 r2 r0               ; disabled
    pop r2
    pop r1
    reti

Main:
    load 1 r1
    write INT_ENABLE r0 r1

    load32 USB1 r10
    savpc 8 r14
    jump UsbConnect
    addr2reg TextUsb1 r1
    addr2reg TextStatus r2
    savpc 8 r14
    jump Line

    load32 USB2 r10
    savpc 8 r14
    jump UsbConnect
    addr2reg TextUsb2 r1
    addr2reg TextStatus r2
    savpc 8 r14
    jump Line

    ; ENC28J60: bank 0, a DMA copy of 0000h-000Fh to 1000h, DMAIF cleared, and
    ; INTIE and DMAIE in EIE
    load32 ETH r10
    load 0xBF r1                ; Bit Field Clear of ECON1
    load 0x03 r2                ; BSEL1 and BSEL0
    savpc 8 r14
    jump EncCommand
    load 0x50 r1                ; Write Control Register, EDMASTL (10h)
    load 0x00 r2
    savpc 8 r14
    jump EncCommand
    load 0x51 r1                ; EDMASTH
    savpc 8 r14
    jump EncCommand
    load 0x52 r1                ; EDMANDL
    load 0x0F r2
    savpc 8 r14
    jump EncCommand
    load 0x53 r1                ; EDMANDH
    load 0x00 r2
    savpc 8 r14
    jump EncCommand
    load 0x54 r1                ; EDMADSTL
    savpc 8 r14
    jump EncCommand
    load 0x55 r1                ; EDMADSTH
    load 0x10 r2
    savpc 8 r14
    jump EncCommand
    load 0xBC r1                ; Bit Field Clear of EIR
    load 0x20 r2                ; DMAIF
    savpc 8 r14
    jump EncCommand
    load 0x5B r1                ; Write Control Register, EIE
    load 0xA0 r2                ; INTIE and DMAIE
    savpc 8 r14
    jump EncCommand
    savpc 8 r14
    jump Arm
    load 0x9F r1                ; Bit Field Set of ECON1
    load 0x20 r2                ; DMAST: the copy starts
    savpc 8 r14
    jump EncCommand
    savpc 8 r15
    jump WaitGot
    or r5 r0 r11
    load 1 r1                   ; Read Control Register, EIR (1Ch)
    write CONTROL r10 r1
    load 0x1C r1
    write BYTE r10 r1
    read BYTE r10 r12
    write CONTROL r10 r0
    and r12 0x20 r12
    savpc 8 r15
    jump Delay
    load 0xBC r1                ; Bit Field Clear of EIR
    load 0x20 r2                ; DMAIF, which releases the pin
    savpc 8 r14
    jump EncCommand
    load 0x5B r1                ; EIE
    load 0x00 r2
    savpc 8 r14
    jump EncCommand
    addr2reg TextEth r1
    addr2reg TextEir r2
    savpc 8 r14
    jump Line

    write INT_ENABLE r0 r0
    jump BOOT_ROM

; Resets the CH376 on bus r10, and makes it connect its USB device again. Then r11 is
; the interrupt's number (0 for none), and r12 the status from GET_STATUS. Uses r1 to
; r9, and r8 for the return address. Returns with r14.
UsbConnect:
    or r14 r0 r8
    load 0x05 r1                ; RESET_ALL
    savpc 8 r15
    jump UsbCommand
    write CONTROL r10 r0
    load32 MS_100 r9
    savpc 8 r15
    jump Wait
    load 7 r2                   ; SET_USB_MODE: host, with a reset of the USB bus
    savpc 8 r15
    jump UsbMode
    load32 MS_50 r9
    savpc 8 r15
    jump Wait
    read STATUS r10 r1
    beq r1 r0 UsbQuiet
    load 0x22 r1                ; GET_STATUS, so the pin is released
    savpc 8 r15
    jump UsbCommand
    read BYTE r10 r1
    write CONTROL r10 r0
UsbQuiet:
    savpc 8 r14
    jump Arm
    load 6 r2                   ; SET_USB_MODE: host, with SOFs
    savpc 8 r15
    jump UsbMode
    savpc 8 r15
    jump WaitGot
    or r5 r0 r11
    load 0x22 r1                ; GET_STATUS
    savpc 8 r15
    jump UsbCommand
    read BYTE r10 r12
    write CONTROL r10 r0
    jumpr 0 r8

; SET_USB_MODE with the mode in r2 on the CH376 on bus r10, and its answer read
; after 1 ms. Uses r1, r9. Returns with r15.
UsbMode:
    push r15
    load 0x15 r1
    savpc 8 r15
    jump UsbCommand
    write BYTE r10 r2
    load32 MS_1 r9
    savpc 8 r15
    jump Wait
    read BYTE r10 r1
    write CONTROL r10 r0
    pop r15
    jumpr 0 r15

; Selects the CH376 on bus r10, sends the command in r1, and waits 2 us, as the CH376
; needs after each byte. Uses r9. Returns with r15.
UsbCommand:
    push r15
    load 1 r9
    write CONTROL r10 r9
    write BYTE r10 r1
    savpc 8 r15
    jump Delay
    pop r15
    jumpr 0 r15

; The ENC28J60 command r1 with the byte r2, on bus r10, and the chip select high for
; 2 us after it. Uses r9. Returns with r14.
EncCommand:
    load 1 r9
    write CONTROL r10 r9
    write BYTE r10 r1
    write BYTE r10 r2
    write CONTROL r10 r0
    savpc 8 r15
    jump Delay
    jumpr 0 r14

; Clears Got, and enables bus r10's interrupt. Returns with r14.
Arm:
    addr2reg Got r9
    write 0 r9 r0
    load 1 r9
    write INTERRUPT r10 r9
    jumpr 0 r14

; Waits until Got isn't 0, for at most a second, and returns it in r5. Uses r9.
; Returns with r15.
WaitGot:
    load32 SECOND r9
WaitGotNext:
    addr2reg Got r5
    read 0 r5 r5
    bne r5 r0 WaitGotDone
    sub r9 1 r9
    bne r9 r0 WaitGotNext
WaitGotDone:
    jumpr 0 r15

; About 2 us. Uses r9. Returns with r15.
Delay:
    load 50 r9
; r9 times 40 ns. Returns with r15.
Wait:
    sub r9 1 r9
    bne r9 r0 Wait
    jumpr 0 r15

; Prints the device's line: the text at r1, "int" r11, the text at r2 and r12, and
; "pin" with STATUS of bus r10. Uses r1 to r7. Returns with r14.
Line:
    or r2 r0 r6
    savpc 8 r13
    jump PrintText
    addr2reg TextInt r1
    or r11 r0 r5
    savpc 8 r15
    jump Field
    or r6 r0 r1
    or r12 r0 r5
    savpc 8 r15
    jump Field
    addr2reg TextPin r1
    read STATUS r10 r5
    savpc 8 r15
    jump Field
    addr2reg TextNewline r1
    savpc 8 r13
    jump PrintText
    jumpr 0 r14

; Prints the text at r1 and r5 in hex. Returns with r15.
Field:
    savpc 8 r13
    jump PrintText
    or r5 r0 r1
    savpc 8 r13
    jump PrintHex
    jumpr 0 r15

; Prints the string at r1, up to its 0. Uses r1 and r2. Returns with r13.
PrintText:
    readbu 0 r1 r2
    beq r2 r0 PrintTextDone
    write UART_TRANSMIT r0 r2
    add r1 1 r1
    jump PrintText
PrintTextDone:
    jumpr 0 r13

; Prints r1 as 8 hex digits. Uses r1 to r4. Returns with r13.
PrintHex:
    load 8 r3
    load 10 r4
PrintHexNext:
    shiftr r1 28 r2
    shiftl r1 4 r1
    blt r2 r4 PrintHexDigit
    add r2 39 r2
PrintHexDigit:
    add r2 '0' r2
    write UART_TRANSMIT r0 r2
    sub r3 1 r3
    bne r3 r0 PrintHexNext
    jumpr 0 r13

Got:
    .dw 0
TextUsb1:
    .ds "usb1"
TextUsb2:
    .ds "usb2"
TextEth:
    .ds "eth"
TextInt:
    .ds " int "
TextStatus:
    .ds " status "
TextEir:
    .ds " eir "
TextPin:
    .ds " pin "
TextNewline:
    .ds "\r\n"
