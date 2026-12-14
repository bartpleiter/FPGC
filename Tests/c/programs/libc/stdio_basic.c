#include <stdio.h>
#include "inc/pr.h"
int main(void) {
    int r;
    r = putchar('A'); nl(); pr(r); nl();
    r = putchar(256 + 'B'); nl(); pr(r); nl();
    r = putchar(-1); nl(); pr(r); nl();
    pr(puts("a line") >= 0);
    pr(fputs("no newline", stdout) >= 0); nl();
    pr(fputc('x', stdout)); pr(putc('y', stdout)); nl();
    pr(fputs("hidden\n", stderr) >= 0); pr(fputc('z', stderr)); nl();
    pr(getchar() == EOF); pr(fgetc(stdin) == EOF); pr(getc(stdin)); nl();
    pr(fflush(stdout)); pr(fflush(stderr)); nl();
    pr(EOF); pr(NULL == (void *)0); nl();
    return 0;
}
