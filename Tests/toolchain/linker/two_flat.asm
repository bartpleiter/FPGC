; two_a.asm and two_b.asm linked in that order, by hand
Start:
    addr2reg Shared r1
LoopA:
    jump Other
    bne r1 r0 LoopA
    halt
Other:
    savpc Shared r2
LoopB:
    beq r2 r0 LoopB
    jump Start
Shared:
    .dw Other Start
