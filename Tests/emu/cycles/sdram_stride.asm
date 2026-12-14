; L1D indexes: five dirty lines 4 KiB apart (0, 4, 8, 12, 16 KiB from 0x10000), in 20 rounds.
; With 128 lines all five share an index; with 512 only 0 and 16 KiB do (--lines).
main:
    load32 0x10000 r2
    load 20 r1
loop:
    read 0 r2 r3
    add r3 1 r3
    write 0 r2 r3
    read 4096 r2 r4
    add r4 r3 r4
    write 4096 r2 r4
    read 8192 r2 r5
    add r5 r4 r5
    write 8192 r2 r5
    read 12288 r2 r6
    add r6 r5 r6
    write 12288 r2 r6
    read 16384 r2 r7
    add r7 r6 r7
    write 16384 r2 r7
    sub r1 1 r1
    bne r1 r0 loop
    halt
