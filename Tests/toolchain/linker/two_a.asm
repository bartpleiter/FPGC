; two objects that use each other's globals, both with a local label named Loop
.global Start Shared
Start:
    addr2reg Shared r1
Loop:
    jump Other
    bne r1 r0 Loop
    halt
.data shared
Shared:
    .dw Other Start
