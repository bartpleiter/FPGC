#include <stdio.h>
/* 7.19.6.2p9: the 0x prefix counts against the field width */
int main(void) {
    unsigned u = 7; int i = 7, n = -1, r;
    r = sscanf("0X1f", "%2x%n", &u, &n); printf("%d %u %d\n", r, u, n);
    u = 7; n = -1;
    r = sscanf("0x1f", "%3x%n", &u, &n); printf("%d %u %d\n", r, u, n);
    r = sscanf("0x1f", "%3i%n", &i, &n); printf("%d %d %d\n", r, i, n);
    i = 7; n = -1;
    r = sscanf("0x1f", "%4i%n", &i, &n); printf("%d %d %d\n", r, i, n);
    u = 7; n = -1;
    r = sscanf("0x", "%x%n", &u, &n); printf("%d %u %d\n", r, u, n);
    u = 7; n = -1;
    return 0;
}
