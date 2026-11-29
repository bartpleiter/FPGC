; Flash writer, a program that the boot ROM loads over the UART.
; Writes an image to flash 1, for the boot ROM to load when the leftmost DIP switch is
; on. It prints "flash: ready" and receives the image as the boot ROM receives a
; program: "L", the length in bytes (a multiple of 4, at most 16 MiB minus 8), the
; program and its CRC-32, each word lowest byte first. It answers "flash: ok <crc>" or
; "flash: bad <crc>" (and waits again), as the boot ROM does.
;
; The flash gets the length, the program and the CRC from address 0: the 64 KiB blocks
; they need are erased, and programmed a page at a time. Then it reads them back with
; Fast Read Quad Output (6Bh), compares every word, and prints "flash: written <crc>"
; or "flash: verify bad <number of wrong words>". Then it returns to the boot ROM.
;
; Registers: r10 flash 1's bus, r6 the length, r5 the CRC, r11 the bytes in the flash,
; r12 a flash address, r7 a buffer address. Functions are called with r15, except
; ReceiveByte (r14), and the flash functions (r13).

.equ UART_TRANSMIT 0xFFFF8000
.equ UART_RECEIVE 0xFFFF8004
.equ UART_STATUS 0xFFFF8008
.equ FLASH1 0xFFFF8400
.equ SPI_BYTE 0
.equ SPI_WORD 4
.equ SPI_CONTROL 8
.equ BOOT_ROM 0x04000000
.equ BUFFER 0x01000000          ; the image in SDRAM: length, program, CRC
.equ FLASH_END 0x00FFFFF8       ; 16 MiB minus the length and the CRC
.equ BLOCK 0x10000

    load32 FLASH1 r10

Ready:
    addr2reg TextReady r1
    savpc 8 r15
    jump PrintText

; Waits for the command "L"
Command:
    savpc 8 r14
    jump ReceiveByte
    load 'L' r2
    bne r1 r2 Command

; The length in r6, a multiple of 4 and at most FLASH_END
    savpc 8 r15
    jump ReceiveWord
    or r3 r0 r6
    and r6 3 r2
    bne r2 r0 BadLength
    load32 FLASH_END r2
    bgt r6 r2 BadLength

; The image into the buffer: the length, then the program, word by word into the CRC
    load32 BUFFER r7
    write 0 r7 r6
    add r7 4 r7
    load32 0xFFFFFFFF r5
    add r7 r6 r12               ; the program's end
ReceiveProgram:
    beq r7 r12 Received
    savpc 8 r15
    jump ReceiveWord
    savpc 8 r15
    jump CrcWord
    write 0 r7 r3
    add r7 4 r7
    jump ReceiveProgram

; The PC's CRC in r3, compared with the program's, and after the program in the buffer
Received:
    not r5 r5
    savpc 8 r15
    jump ReceiveWord
    write 0 r7 r3
    bne r3 r5 Bad
    addr2reg TextOk r1
    savpc 8 r15
    jump PrintText
    or r5 r0 r1
    savpc 8 r15
    jump PrintHex
    addr2reg TextNewline r1
    savpc 8 r15
    jump PrintText

; Erase the blocks of the image
    add r6 8 r11                ; the bytes in the flash
    load 0 r12
EraseBlock:
    savpc 8 r13
    jump WriteEnable
    load 1 r1
    write SPI_CONTROL r10 r1
    load 0xD8 r1                ; Block Erase 64 KiB
    savpc 8 r15
    jump Command3
    write SPI_CONTROL r10 r0
    savpc 8 r13
    jump WaitDone
    load32 BLOCK r1
    add r12 r1 r12
    blt r12 r11 EraseBlock

; Program the image a page at a time, from the buffer
    load 0 r12
    load32 BUFFER r7
ProgramPage:
    savpc 8 r13
    jump WriteEnable
    load 1 r1
    write SPI_CONTROL r10 r1
    load 0x02 r1                ; Page Program
    savpc 8 r15
    jump Command3
    load 64 r8                  ; the words of a page, or the rest of the image
    sub r11 r12 r2
    shiftr r2 2 r2
    bgt r8 r2 ProgramLast
    jump ProgramWord
ProgramLast:
    or r2 r0 r8
ProgramWord:
    read 0 r7 r1
    write SPI_WORD r10 r1
    add r7 4 r7
    sub r8 1 r8
    bne r8 r0 ProgramWord
    write SPI_CONTROL r10 r0
    savpc 8 r13
    jump WaitDone
    add r12 256 r12
    blt r12 r11 ProgramPage

; Read it back with 6Bh, and count the words that differ from the buffer in r9
    load 1 r1
    write SPI_CONTROL r10 r1
    load 0x6B r1
    write SPI_WORD r10 r1       ; 6Bh, address 0
    load 3 r1                   ; QUAD
    write SPI_CONTROL r10 r1
    read SPI_WORD r10 r1        ; the 8 dummy clocks
    load32 BUFFER r7
    add r7 r11 r12
    load 0 r9
Verify:
    read SPI_WORD r10 r1
    read 0 r7 r2
    beq r1 r2 VerifyNext
    add r9 1 r9
VerifyNext:
    add r7 4 r7
    bne r7 r12 Verify
    write SPI_CONTROL r10 r0
    bne r9 r0 VerifyBad
    addr2reg TextWritten r1
    savpc 8 r15
    jump PrintText
    or r5 r0 r1
    savpc 8 r15
    jump PrintHex
    addr2reg TextNewline r1
    savpc 8 r15
    jump PrintText
    jump BOOT_ROM

VerifyBad:
    addr2reg TextVerifyBad r1
    savpc 8 r15
    jump PrintText
    or r9 r0 r1
    savpc 8 r15
    jump PrintHex
    addr2reg TextNewline r1
    savpc 8 r15
    jump PrintText
    jump BOOT_ROM

Bad:
    addr2reg TextBad r1
    savpc 8 r15
    jump PrintText
    or r5 r0 r1
    savpc 8 r15
    jump PrintHex
    addr2reg TextNewline r1
    savpc 8 r15
    jump PrintText
    jump Ready

BadLength:
    addr2reg TextBadLength r1
    savpc 8 r15
    jump PrintText
    jump Ready

; Sends the command r1 and the address r12, its high byte first, as one word. Uses r2
; and r3.
Command3:
    shiftr r12 16 r2
    and r2 0xFF r2
    shiftl r2 8 r2
    or r1 r2 r1
    shiftr r12 8 r2
    and r2 0xFF r2
    shiftl r2 16 r2
    or r1 r2 r1
    and r12 0xFF r2
    shiftl r2 24 r2
    or r1 r2 r1
    write SPI_WORD r10 r1
    jumpr 0 r15

; Write Enable. Uses r1. Returns with r13.
WriteEnable:
    load 1 r1
    write SPI_CONTROL r10 r1
    load 0x06 r1
    write SPI_BYTE r10 r1
    write SPI_CONTROL r10 r0
    jumpr 0 r13

; Waits until the flash isn't busy, from its status. Uses r1 and r2. Returns with r13.
WaitDone:
    load 1 r1
    write SPI_CONTROL r10 r1
    load 0x05 r1                ; Read Status Register 1
    write SPI_BYTE r10 r1
WaitDoneNext:
    read SPI_BYTE r10 r2
    and r2 1 r2
    bne r2 r0 WaitDoneNext
    write SPI_CONTROL r10 r0
    jumpr 0 r13

; Adds the four bytes of r3, lowest first, to the CRC-32 in r5, one bit at a time.
; Uses r1, r2, r4, r8 and r9.
CrcWord:
    load32 0xEDB88320 r4        ; the CRC-32's polynomial, bits reversed
    or r3 r0 r1
    load 4 r8
CrcByte:
    and r1 0xFF r2
    xor r5 r2 r5
    load 8 r9
CrcBit:
    and r5 1 r2
    shiftr r5 1 r5
    beq r2 r0 CrcNext
    xor r5 r4 r5
CrcNext:
    sub r9 1 r9
    bne r9 r0 CrcBit
    shiftr r1 8 r1
    sub r8 1 r8
    bne r8 r0 CrcByte
    jumpr 0 r15

; Waits for a byte, and returns it in r1. Uses r2. Returns with r14.
ReceiveByte:
    read UART_STATUS r0 r2
    and r2 1 r2                 ; a byte is waiting
    beq r2 r0 ReceiveByte
    read UART_RECEIVE r0 r1
    jumpr 0 r14

; Receives a word, lowest byte first, into r3. Uses r1, r2, r8 and r14.
ReceiveWord:
    load 0 r3
    load 0 r8
ReceiveWordNext:
    savpc 8 r14
    jump ReceiveByte
    shiftl r1 r8 r1
    or r3 r1 r3
    add r8 8 r8
    load 32 r2
    bne r8 r2 ReceiveWordNext
    jumpr 0 r15

; Prints the string at r1, up to its 0. Uses r1 and r2.
PrintText:
    readbu 0 r1 r2
    beq r2 r0 PrintTextDone
    write UART_TRANSMIT r0 r2
    add r1 1 r1
    jump PrintText
PrintTextDone:
    jumpr 0 r15

; Prints r1 as 8 hex digits. Uses r1 to r4.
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
    jumpr 0 r15

TextReady:
    .ds "flash: ready\r\n"
TextOk:
    .ds "flash: ok "
TextBad:
    .ds "flash: bad "
TextBadLength:
    .ds "flash: bad length\r\n"
TextWritten:
    .ds "flash: written "
TextVerifyBad:
    .ds "flash: verify bad "
TextNewline:
    .ds "\r\n"
