/* putc: the runtime's character output: the byte to the UART's address, as a word
 * write, because the UART device takes words only.
 * Defines only __b32_putc: libc's stdio.c calls it, and nothing else may share
 * this member (archive members are taken whole). */
int __b32_putc(int c) {
    *(volatile unsigned *)0xFFFF8000u = (unsigned)c;
    return c;
}
