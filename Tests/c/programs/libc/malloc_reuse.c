#include <stdio.h>
#include <stdlib.h>
#include "inc/pr.h"
/* 400 MiB allocated in all, never more than 3 MiB at once: freed memory must be reused (and merged). */
int main(void) {
    char *a, *b, *c;
    int i, ok = 1;
    for (i = 0; i < 200; i++) {
        a = malloc(1 << 20); b = malloc(1 << 19); c = malloc(1 << 19);
        if (!a || !b || !c) { ok = 0; break; }
        a[0] = 1; a[(1 << 20) - 1] = 2; b[0] = 3; c[(1 << 19) - 1] = 4;
        ok &= a[0] + a[(1 << 20) - 1] + b[0] + c[(1 << 19) - 1] == 10;
        free(b); free(c); free(a);
    }
    pr(ok); pr(i); nl();
    /* small pieces freed in an order that leaves holes, then one block as big as all of them */
    {
        char *p[64];
        for (i = 0; i < 64; i++) p[i] = malloc(1 << 16);
        for (i = 0; i < 64; i += 2) free(p[i]);
        for (i = 1; i < 64; i += 2) free(p[i]);
        for (i = 0; i < 300; i++) { a = malloc(1 << 22); if (!a) { ok = 0; break; } a[(1 << 22) - 1] = 5; free(a); }
        pr(ok); pr(i); nl();
    }
    return 0;
}
