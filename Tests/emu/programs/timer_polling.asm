; The timer without its interrupt. One-shot: COUNT counts down one per step, STATUS
; reads 1 once it has expired, COUNT is then 0, and a write to STATUS clears it.
; Periodic: COUNT reloads, and the program counts the expirations it sees. CONTROL
; keeps only its two bits.
; devices
    load32 0xFFFF8200 r10       ; the timer
    load 5 r1
    write 0 r10 r1              ; COUNT = 5, one-shot
    read 0 r10 r2               ; 4 or so: it counts while the program runs
OneShot:
    read 8 r10 r3               ; STATUS
    beq r3 r0 OneShot
    read 0 r10 r4               ; expected=r4=0
    write 8 r10 r0              ; clear
    read 8 r10 r5               ; expected=r5=0
    load 0xFF r1
    write 4 r10 r1              ; CONTROL = 3: periodic, interrupt enabled (no INT_ENABLE here)
    read 4 r10 r6               ; expected=r6=3
    load 1 r1
    write 4 r10 r1              ; CONTROL = 1: periodic, no interrupt
    load 7 r1
    write 0 r10 r1              ; COUNT = 7
    load 0 r7                   ; expirations seen
    load 100 r8
Loop:
    read 8 r10 r3
    beq r3 r0 NotYet
    add r7 1 r7
    write 8 r10 r0
NotYet:
    sub r8 1 r8
    bne r8 r0 Loop
    read 0 r10 r9               ; somewhere in 1..7
    write 4 r10 r0              ; stop
    halt
