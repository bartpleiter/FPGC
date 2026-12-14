/* C99 7.19.6.2p10: the field width limits the characters a conversion reads.
   "%1f" reads only "i" from "inf", which is not a floating-point item, so the
   conversion fails and returns 0 with f unchanged (glibc agrees). libc/stdio.c:691
   (scan_fp, the inf/nan branch) reads the whole word without checking the width,
   stores inf, and returns 1. Expected: gcc prints "0 7", b32cc prints "1 inf". */
#include <stdio.h>
int main(void) {
    float f = 7;
    int r = sscanf("inf", "%1f", &f);
    printf("%d %g\n", r, (double)f);
    return 0;
}
