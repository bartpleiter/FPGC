; A loop without a halt: stops after --max-steps with "error: no HALT within N steps".
Main:
    load 0 r1
Loop:
    add r1 1 r1
    jump Loop
