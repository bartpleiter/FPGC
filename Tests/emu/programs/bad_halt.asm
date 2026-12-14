Main:
    load 1 r1
    .dw 0xFFFFFFFE ; a HALT whose low bits are not all ones
    halt
