/* 6.9.2p2-3: an incomplete array tentatively defined, then completed by an initializer */
#include <stdio.h>
int a[];
int a[] = { 1, 2, 3 };
int main(void) {
    printf("%d %d\n", (int)sizeof a, a[2]);
    return 0;
}
