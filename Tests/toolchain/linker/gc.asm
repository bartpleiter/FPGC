; --gc-sections keeps the first object's first section and every section it references, transitively
.text start
Start:
    jump Used
.text unused
Unused:
    addr2reg Dead r1
    halt
.text used
Used:
    addr2reg Live r2
    halt
.data dead
Dead:
    .dw 7
.data live
Live:
    .dw 9 Live2
.rodata live2
Live2:
    .dw 4
