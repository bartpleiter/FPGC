#include <math.h>
#include <stdio.h>
int main(void) {
    int n = 0;
#ifdef INFINITY
    n |= 1;
#endif
#ifdef NAN
    n |= 2;
#endif
#ifdef FP_NAN
    n |= 4;
#endif
#ifdef HUGE_VALF
    n |= 8;
#endif
    printf("%d\n", n);
    return 0;
}
