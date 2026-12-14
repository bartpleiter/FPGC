/* the statement attribute `fallthrough' is ignored */
#include <stdio.h>
static int f(int x) {
    int r = 0;
    switch (x) {
    case 0:
        r += 1;
        __attribute__((fallthrough));
    case 1:
        r += 10;
        __attribute__((__fallthrough__));
    case 2:
        r += 100;
        break;
    default:
        r = -1;
    }
    return r;
}
int main(void) {
    printf("%d %d %d %d\n", f(0), f(1), f(2), f(3));
    return 0;
}
