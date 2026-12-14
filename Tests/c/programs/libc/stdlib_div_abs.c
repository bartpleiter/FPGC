#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include "inc/pr.h"
int main(void) {
    div_t d;
    ldiv_t l;
    lldiv_t q;
    int a[] = { 7, -7, 7, -7, 0, 1, INT_MAX }, b[] = { 2, 2, -2, -2, 5, 1, -1 };
    int i;
    for (i = 0; i < 7; i++) { d = div(a[i], b[i]); pr(d.quot); pr(d.rem); }
    nl();
    l = ldiv(-1000000007L, 10L); pr(l.quot); pr(l.rem); l = ldiv(LONG_MIN, 3L); pr(l.quot); pr(l.rem); nl();
    q = lldiv(-10000000000LL, 7LL); pr(q.quot == -1428571428LL); pr((long)q.rem); q = lldiv(LLONG_MAX, 1000000000000LL); pr(q.quot == 9223372LL); pr(q.rem == 36854775807LL); nl();
    pr(abs(-5)); pr(abs(5)); pr(abs(0)); pr(abs(-INT_MAX)); pr(labs(-123456789L)); pr(llabs(-5000000000LL) == 5000000000LL); nl();
    pr(sizeof(div_t) == 2 * sizeof(int)); pr(EXIT_SUCCESS); pr(EXIT_FAILURE); nl();
    return 0;
}
