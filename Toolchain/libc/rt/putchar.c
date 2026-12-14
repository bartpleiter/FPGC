/* putchar: for programs linked as objects that call putchar without the libc:
 * libc's own stdio.c member defines putchar, and the linker takes this member only
 * when nothing else did. Defines only putchar. */
int __b32_putc(int c);
int putchar(int c) { return __b32_putc(c); }
