; ccache timing: one right after reset, one behind two nops, one behind a divide
; (the divider keeps EX and IF/ID stalled), and two ccache in a row.
main:
    ccache
    nop
    nop
    ccache
    load 7 r1
    load 3 r2
    divs r3 r1 r2
    ccache
    ccache
    halt
