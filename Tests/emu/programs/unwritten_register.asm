Main:
    load 1 r1
    add r1 r2 r3   ; r2 was never written: strict mode stops here
    or r3 r0 r15
    halt
