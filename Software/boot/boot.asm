; Boot ROM
; Quiets all devices, clears the FSX's memories (a black screen), and prints the error
; register. Then, with the leftmost DIP switch
; on, it loads a program from flash 1 into SDRAM and runs it. Otherwise, or if the
; flash has no valid program, it prints "boot: ready" and loads a program over the
; UART into SDRAM and runs it.
;
; The flash holds, from address 0, the length in bytes (a multiple of 4, at most 16 MiB
; minus 8), the program and its CRC-32, each word lowest byte first. The ROM answers
; "boot: flash ok <crc>" and runs it, or "boot: flash bad <crc>" or "boot: flash bad
; length" and goes on with the UART.
;
; Over the UART, the PC sends "L", then the same as in the flash, with a length of at
; most 64 MiB. The ROM answers "boot: ok <crc>" and runs it, or "boot: bad <crc>" and
; waits again. Other bytes are ignored.
;
; The program goes to SDRAM from address 0. A program may return by jumping to the
; first ROM address, as a soft reset.
;
; Functions are called with `savpc 8 r15` and `jump`, and return with `jumpr 0 r15`.
; ReceiveByte is called with r14 instead, so ReceiveWord can call it.

.equ PC_BACKUP 0xFFFFFF00
.equ SP 0xFFFFFF04
.equ ERR_STATUS 0xFFFFFF08
.equ ERR_PC 0xFFFFFF0C
.equ INT_ENABLE 0xFFFFFF10
.equ UART_TRANSMIT 0xFFFF8000
.equ UART_RECEIVE 0xFFFF8004
.equ UART_STATUS 0xFFFF8008
.equ UART_CONTROL 0xFFFF800C
.equ TIMER_COUNT 0xFFFF8200
.equ TIMER_CONTROL 0xFFFF8204
.equ TIMER_STATUS 0xFFFF8208
.equ BOARD_SWITCHES 0xFFFF8304
.equ FLASH1 0xFFFF8400
.equ SPI_WORD 4
.equ SPI_CONTROL 8
.equ SPI_INTERRUPT 16
.equ SPI_END 0xFFFF8A00         ; after the last of the six SPI buses
.equ FSX_SCROLL_X 0xFFFF8A00
.equ FSX_SCROLL_Y 0xFFFF8A04
.equ FSX_LAYERS 0xFFFF8A08
.equ FSX_BACKDROP 0xFFFF8A0C
.equ FSX_STATUS 0xFFFF8A10
.equ FSX_CONTROL 0xFFFF8A14
.equ FSX_MEMORY 0x05000000
.equ FSX_MEMORY_END 0x05020000  ; after the eight memories
.equ FLASH_SWITCH 8             ; the leftmost DIP switch, 0 when it's on
.equ FLASH_END 0x00FFFFF8       ; 16 MiB minus the length and the CRC
.equ SDRAM_END 0x04000000

Start:
    write INT_ENABLE r0 r0      ; no interrupts
    write PC_BACKUP r0 r0
    write SP r0 r0              ; an empty stack
    write UART_CONTROL r0 r0    ; no interrupt
    write TIMER_CONTROL r0 r0   ; one-shot, no interrupt
    write TIMER_COUNT r0 r0     ; stopped
    write TIMER_STATUS r0 r0    ; the flag cleared
    load32 FLASH1 r1
    load32 SPI_END r2
QuietSpi:
    write SPI_CONTROL r1 r0     ; deselected
    write SPI_INTERRUPT r1 r0   ; no interrupt
    add r1 0x100 r1
    bne r1 r2 QuietSpi
    write FSX_CONTROL r0 r0     ; no interrupt
    write FSX_STATUS r0 r0      ; the flag cleared
    write FSX_LAYERS r0 r0      ; only the backdrop
    write FSX_BACKDROP r0 r0    ; colour 0, black
    write FSX_SCROLL_X r0 r0
    write FSX_SCROLL_Y r0 r0
    load32 FSX_MEMORY r1
    load32 FSX_MEMORY_END r2
ClearFsx:                       ; 16 words per loop
    write 0 r1 r0
    write 4 r1 r0
    write 8 r1 r0
    write 12 r1 r0
    write 16 r1 r0
    write 20 r1 r0
    write 24 r1 r0
    write 28 r1 r0
    write 32 r1 r0
    write 36 r1 r0
    write 40 r1 r0
    write 44 r1 r0
    write 48 r1 r0
    write 52 r1 r0
    write 56 r1 r0
    write 60 r1 r0
    add r1 64 r1
    bne r1 r2 ClearFsx

    ; boot: err <ERR_STATUS> pc <ERR_PC>
    addr2reg TextErr r1
    savpc 8 r15
    jump PrintText
    read ERR_STATUS r0 r1
    savpc 8 r15
    jump PrintHex
    addr2reg TextPc r1
    savpc 8 r15
    jump PrintText
    read ERR_PC r0 r1
    savpc 8 r15
    jump PrintHex
    write ERR_STATUS r0 r0      ; clears the error register
    addr2reg TextNewline r1
    savpc 8 r15
    jump PrintText

    read BOARD_SWITCHES r0 r1
    and r1 FLASH_SWITCH r1
    beq r1 r0 Flash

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

; The length in r6, a multiple of 4 and at most 64 MiB
    savpc 8 r15
    jump ReceiveWord
    or r3 r0 r6
    and r6 3 r2
    bne r2 r0 BadLength
    load32 SDRAM_END r2
    bgt r6 r2 BadLength

; The program: each word to SDRAM at r7, and into the CRC in r5
    load32 0xFFFFFFFF r5
    load 0 r7
LoadWord:
    beq r7 r6 LoadDone
    savpc 8 r15
    jump ReceiveWord
    savpc 8 r15
    jump CrcWord
    write 0 r7 r3
    add r7 4 r7
    jump LoadWord

; The PC's CRC in r3, compared with the program's
LoadDone:
    not r5 r5
    savpc 8 r15
    jump ReceiveWord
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
Run:
    ccache                      ; the program to SDRAM, and out of the caches
    jump 0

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

; The flash: Read Data (03h) from address 0, in words. r10 is flash 1's bus.
Flash:
    load32 FLASH1 r10
    load 1 r1
    write SPI_CONTROL r10 r1    ; selects the flash
    load 0x03 r1
    write SPI_WORD r10 r1       ; 03h and the address 0
    read SPI_WORD r10 r6        ; the length
    and r6 3 r2
    bne r2 r0 FlashBadLength
    load32 FLASH_END r2
    bgt r6 r2 FlashBadLength
    load32 0xFFFFFFFF r5
    load 0 r7
FlashWord:
    beq r7 r6 FlashDone
    read SPI_WORD r10 r3
    savpc 8 r15
    jump CrcWord
    write 0 r7 r3
    add r7 4 r7
    jump FlashWord

; The flash's CRC in r3, compared with the program's
FlashDone:
    not r5 r5
    read SPI_WORD r10 r3
    write SPI_CONTROL r10 r0
    bne r3 r5 FlashBad
    addr2reg TextFlashOk r1
    savpc 8 r15
    jump PrintText
    or r5 r0 r1
    savpc 8 r15
    jump PrintHex
    addr2reg TextNewline r1
    savpc 8 r15
    jump PrintText
    jump Run

FlashBad:
    addr2reg TextFlashBad r1
    savpc 8 r15
    jump PrintText
    or r5 r0 r1
    savpc 8 r15
    jump PrintHex
    addr2reg TextNewline r1
    savpc 8 r15
    jump PrintText
    jump Ready

FlashBadLength:
    write SPI_CONTROL r10 r0
    addr2reg TextFlashBadLength r1
    savpc 8 r15
    jump PrintText
    jump Ready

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
    load 8 r3                   ; digits left
    load 10 r4
PrintHexNext:
    shiftr r1 28 r2             ; the highest digit
    shiftl r1 4 r1
    blt r2 r4 PrintHexDigit
    add r2 39 r2                ; a to f: 'a' is '0' + 10 + 39
PrintHexDigit:
    add r2 '0' r2
    write UART_TRANSMIT r0 r2
    sub r3 1 r3
    bne r3 r0 PrintHexNext
    jumpr 0 r15

TextErr:
    .ds "boot: err "
TextPc:
    .ds " pc "
TextReady:
    .ds "boot: ready\r\n"
TextOk:
    .ds "boot: ok "
TextBad:
    .ds "boot: bad "
TextBadLength:
    .ds "boot: bad length\r\n"
TextFlashOk:
    .ds "boot: flash ok "
TextFlashBad:
    .ds "boot: flash bad "
TextFlashBadLength:
    .ds "boot: flash bad length\r\n"
TextNewline:
    .ds "\r\n"
