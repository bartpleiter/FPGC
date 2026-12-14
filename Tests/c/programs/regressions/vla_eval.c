/* 6.5.3.4: sizeof of a variably modified type evaluates its size expression */
#include <stdio.h>
int main(void) {
    int n = 2;
    int m = 4;
    printf("%d\n", (int)sizeof(int[n++]));
    printf("%d\n", n);
    printf("%d %d\n", (int)sizeof(int[m][n]), m);
    {
        int a[n++ + 1];
        a[0] = 1;
        printf("%d %d %d\n", (int)sizeof a, n, a[0]);
    }
    return 0;
}
