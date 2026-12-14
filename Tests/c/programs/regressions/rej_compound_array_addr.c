#include <stdio.h>
int main(void) {
    int c = 1;
    int (*rowp)[2] = &(int[2]){1, 2};   /* the address of a compound literal (6.5.2.5p5, 6.5.3.2p1) */
    int (*r2)[2] = c ? &(int[2]){3, 4} : 0;
    printf("%d %d\n", (*rowp)[1], (*r2)[0]);
    return 0;
}
