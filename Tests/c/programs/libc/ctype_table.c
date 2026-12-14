#include <stdio.h>
#include <ctype.h>
#include "inc/pr.h"
/* For each class: how many of EOF and 0..255 are in it, and a hash of which. */
int main(void) {
    int (*f[11])(int) = { isalnum, isalpha, iscntrl, isdigit, isgraph, islower, isprint, ispunct, isspace, isupper, isxdigit };
    int k, c;
    unsigned long h, n, lo = 0, up = 0;
    for (k = 0; k < 11; k++) {
        h = 0; n = 0;
        for (c = -1; c < 256; c++)
            if (f[k](c)) { n++; h = h * 31 + (unsigned long)(c + 1); }
        pru(n); pru(h); nl();
    }
    for (c = -1; c < 256; c++) { lo = lo * 7 + (unsigned long)tolower(c); up = up * 7 + (unsigned long)toupper(c); }
    pru(lo); pru(up); pr(tolower(EOF)); pr(toupper('a')); pr(tolower('Q')); pr(toupper('5')); pr(tolower(200)); nl();
    pr(!!isspace('\v')); pr(!!isspace('\f')); pr(!!isprint(' ')); pr(!!isgraph(' ')); pr(!!ispunct('~')); pr(!!iscntrl(127)); nl();
    return 0;
}
