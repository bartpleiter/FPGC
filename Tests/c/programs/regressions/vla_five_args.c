#include <stdio.h>
static int f5(int a, int b, int c, int d, int e) { return a + b + c + d + e; }
int main(void) {
    int n = 4;
    int s[n];
    s[0] = 1; s[1] = 2; s[2] = 3; s[3] = 4;
    printf("%d\n", f5(10, 20, 30, 40, 50));
    printf("%d %d\n", s[1], s[2]);
    return 0;
}
