; A divide directly behind a plain ALU instruction, the baseline cost of the
; divider (34 cycles in total from the ALU's retire).
main:
    load 7 r1
    load 3 r2
    add r5 r1 r1
    divs r4 r1 r2
    halt
