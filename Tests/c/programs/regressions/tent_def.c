/* 6.9.2: tentative definitions; an incomplete array completed by a later declaration */
#include <stdio.h>
int x;
int x = 5;
int x;
int b[];
int b[4];
int c[][3];
int c[][3] = { { 1, 2, 3 }, { 4 } };
int main(void) {
    printf("%d %d\n", x, (int)sizeof b);
    printf("%d %d %d\n", (int)sizeof c, c[1][2], 0);
    return 0;
}
