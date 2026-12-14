#include <stdio.h>
/* 7.19.6.2p9: a white-space directive reads input up to the first non-white-space character
 * and never fails; with input "" the result is 0 (no conversion failed), not EOF (glibc) */
int main(void) {
    int n = -999, r;
    r = sscanf("", " %n", &n);
    printf("' %%n' r=%d n=%d\n", r, n);
    n = -999;
    r = sscanf("", "%n ", &n);
    printf("'%%n ' r=%d n=%d\n", r, n);
    return 0;
}
