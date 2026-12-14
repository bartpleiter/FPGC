#include <stdio.h>
int main(void) {
    int n = 3;
    int a[4][n];
    int (*p)[n] = a;
    int (*q)[n] = a + 2;
    printf("%d %d\n", (int)(q - p), (int)(p - q));    /* 6.5.6p9: 2 and -2 elements */
    printf("%d\n", (int)((char *)q - (char *)p));     /* 24 bytes */
    return 0;
}
