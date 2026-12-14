/* start.c: the C start for programs linked without the libc. crt0.asm jumps
 * here with the stack set; it calls main with no arguments (argv is an empty array)
 * and RETURNS main's status in r1, which
 * crt0 leaves there when it returns to the boot ROM. libc.a's crt.c defines __b32_start
 * too, and since libc.a is linked first, a program with the libc never gets here. */
int main(int argc, char **argv);
int __b32_start(void) {
    static char *empty[1];
    return main(0, empty);
}
