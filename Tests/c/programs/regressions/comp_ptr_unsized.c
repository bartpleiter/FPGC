/* 6.2.7p3: a pointer to an array of unknown size and a pointer to an array of 3 are compatible types */
#include <stdio.h>
int r[3] = { 7, 8, 9 };
int main(void) {
    int (*pu)[] = &r;
    int (*pk)[3] = pu;
    printf("%d %d\n", (*pk)[1], (int)sizeof *pk);
    return 0;
}
