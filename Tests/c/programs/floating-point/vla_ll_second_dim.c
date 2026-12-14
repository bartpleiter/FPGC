#include <stdio.h>
int main(void) { long long n = 3; int a[2][n]; a[1][2] = 9; printf("%d %d\n", (int)sizeof a, a[1][2]); return 0; }
