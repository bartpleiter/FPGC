/* C99 7.19.6.2p10: the field width limits the number of characters a conversion
   reads (the longest input item that matches, at most width characters).
   "%3f" on "1.5e3" may read only "1.5", so f = 1.5. libc/stdio.c:710-713
   (scan_fp, exponent loop) does not check the width, reads "e3", and gives 1500.
   Expected: gcc prints "1 1.5", b32cc prints "1 1500". */
#include <stdio.h>
int main(void) {
    float f = 7;
    int r = sscanf("1.5e3", "%3f", &f);
    printf("%d %g\n", r, (double)f);
    return 0;
}
