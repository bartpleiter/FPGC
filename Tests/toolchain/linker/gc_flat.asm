; gc.asm linked with --gc-sections: text start, text used, rodata live2, data live
Start:
    jump Used
Used:
    addr2reg Live r2
    halt
Live2:
    .dw 4
Live:
    .dw 9 Live2
