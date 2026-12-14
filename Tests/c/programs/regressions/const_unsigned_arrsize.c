/* 6.7.5.2p1, 6.6p6: an array size that is an unsigned constant expression of value 2 */
#include <stdio.h>
int main(void) {
    int arr[(-(unsigned)1 >> 31) + 1];
    printf("%d\n", (int)sizeof arr);
    return 0;
}
