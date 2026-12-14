; Every branch condition, taken and not taken, signed and unsigned. r1 counts the taken
; ones; each skipped "add r2 1 r2" marks a branch that was taken.
Main:
    load32 0xFFFFFFFF r10   ; -1, or the largest unsigned
    load 1 r11
    load 0 r1
    load 0 r2
    beq r11 r11 L1
    add r2 1 r2
L1:
    bne r11 r10 L2
    add r2 1 r2
L2:
    bgt r10 r11 L3
    add r2 1 r2
L3:
    bgts r10 r11 L4
    add r2 1 r2
L4:
    bge r11 r11 L5
    add r2 1 r2
L5:
    bges r10 r11 L6
    add r2 1 r2
L6:
    blt r11 r10 L7
    add r2 1 r2
L7:
    blts r10 r11 L8
    add r2 1 r2
L8:
    ble r10 r11 L9
    add r2 1 r2
L9:
    bles r10 r11 L10
    add r2 1 r2
L10:
    halt
