/* C99 7.19.6.2p10 and 7.20.1.3p3: the input "n" is not the start of a
   floating-point item ("nan" must match in full), so %f fails and returns 0
   with f unchanged (glibc agrees). libc's scan_fp entered the inf/nan
   branch on the letter n alone and returned 1: gcc prints "0 7",
   b32cc printed "1 0". */
#include <stdio.h>
int main(void) {
    float f = 7;
    int r = sscanf("n", "%f", &f);
    printf("%d %g\n", r, (double)f);
    return 0;
}
