; A divide directly behind a read of a CPU-internal register (SP) and behind a
; ROM read: the read's MEM stall and the divider's start, and what that costs.
main:
    load32 0xFFFFFF00 r10
    load 7 r1
    load 3 r2
    read 4 r10 r3           ; CPU-internal register, +1
    divs r4 r1 r2
    addr2reg main r5
    read 0 r5 r6            ; a read of the ROM region
    divs r7 r1 r2
    halt
