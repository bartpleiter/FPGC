#include <stdio.h>
static int t1 = -2.0 < -1.0;
static int t2 = -2.5 < -2.0;
static int t3 = -1.0 > -2.0;
static int t4 = 2.5 < -1.5;
static int t5 = -0.0 > -1.0;
static char arr[(-2.0 < -1.0) ? 3 : 1];
int main(void) {
    printf("%d %d %d %d %d %d\n", t1, t2, t3, t4, t5, (int)sizeof arr);
    return 0;
}
