#include <stdio.h>
int a[2][2][2][2][2][2][2][2][2];
int main(void) {
    a[1][1][1][1][1][1][1][1][1] = 5;
    printf("%d %d\n", (int)sizeof a, a[1][1][1][1][1][1][1][1][1]);
    return 0;
}
