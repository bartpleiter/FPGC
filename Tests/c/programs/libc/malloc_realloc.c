#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "inc/pr.h"
int main(void) {
    int *v = NULL, *w;
    int n, i, ok = 1;
    char *s;
    for (n = 1; n <= 2000; n *= 2) {
        w = realloc(v, n * sizeof *v);
        if (!w) { ok = 0; break; }
        v = w;
        for (i = n / 2; i < n; i++) v[i] = i * 3;
        for (i = 0; i < n; i++) ok &= v[i] == i * 3;
    }
    pr(ok); pr(n); nl();
    v = realloc(v, 10 * sizeof *v);
    for (i = 0; i < 10; i++) ok &= v[i] == i * 3;
    pr(ok); free(v); nl();
    s = realloc(NULL, 6); strcpy(s, "hello"); prs(s);
    s = realloc(s, 4000); prs(s); s = realloc(s, 3); s[2] = 0; prs(s); free(s); nl();
    return 0;
}
