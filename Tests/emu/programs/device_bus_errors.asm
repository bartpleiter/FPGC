; Device registers take only word reads and writes, and only at devices 0 to 3 (the
; oracle has nothing at 4 and up). Each access below is a bad address: strict mode stops
; at the first; hardware mode records each one (ERR_STATUS reads 0x304: the bad-address
; flag, and the kind of the first) and goes on: a refused read gives 0, a refused write
; changes nothing.
; devices
    load32 0xFFFF8000 r10
    load 0x41 r1
    writeb 0 r10 r1             ; a byte write to TRANSMIT: not sent
    readb 8 r10 r2
    readh 8 r10 r3
    writeh 0 r10 r1
    load32 0xFFFF8400 r11       ; device 4
    read 0 r11 r4
    write 0 r11 r1
    load32 0xFFFF9F00 r12       ; device 31
    read 0 r12 r5
    read 16 r10 r6              ; the UART has no register 0x10
    write 0 r10 r1              ; a word write is fine: sends 'A'
    load32 0xFFFFFF00 r13
    read 8 r13 r7               ; ERR_STATUS: expected=r7=0x304
    halt
