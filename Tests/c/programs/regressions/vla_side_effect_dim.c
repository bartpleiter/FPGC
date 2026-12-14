#include <stdio.h>
/* 6.7.5.2p4, 6.8p3: a VLA's size expression is evaluated once when the declaration is reached,
 * side effects included (it read out of bounds in ir.c) */
int main(void) {
    int n = 2, k;
    for (k = 0; k < 3; k++) {
        int a[n++ + 1];
        printf("%d %u\n", n, (unsigned)(sizeof a / sizeof a[0]));
    }
    return 0;
}
