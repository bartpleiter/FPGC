#include <stdio.h>
#include <math.h>
#include <limits.h>
int main(void) {
    /* overflow: the result is HUGE_VAL (C99 7.12.6.5p2, ERANGE) */
    printf("ldexp(3, INT_MAX) = %.17g\n", ldexp(3.0, INT_MAX));
    printf("ldexp(3, 2000) = %.17g\n", ldexp(3.0, 2000));
    printf("ldexp(-3, 1024) = %.17g\n", ldexp(-3.0, 1024));
    return 0;
}
