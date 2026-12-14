/* C99 7.19.6.2p10: a conversion stops at the first character that cannot be part
   of a matching input item; if the item does not match, the conversion fails.
   "2e" is a partial exponent (no digits after e), so %e must fail and f stays 7.
   libc/stdio.c:710-713 (scan_fp, exponent loop) accepts the 'e' without digits
   and strtod() returns 2. Expected: gcc prints "0 7", b32cc prints "1 2". */
#include <stdio.h>
int main(void) {
    float f = 7;
    int r = sscanf("2e", "%e", &f);
    printf("%d %g\n", r, (double)f);
    return 0;
}
