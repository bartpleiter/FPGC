#include <stdio.h>
/* 6.7.5.2p1: a VLA's size is any integer type; here unsigned long long and long long
 * (it failed the IR check "read of a register defined nowhere", sizeof 0) */
int main(void) {
    unsigned int v = 3;
    long long w = 2;
    int vl[(unsigned long long)(v) % 5u + 1];
    char vc[w * 3];
    vl[0] = 1;
    vc[5] = 7;
    printf("%d %d %d %d\n", (int)sizeof vl, vl[0], (int)sizeof vc, vc[5]);
    return 0;
}
