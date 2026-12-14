#include <stdio.h>
#include <math.h>
int main(void) {
    /* results in the subnormal range: round to nearest, ties to even (C99 7.12.6.5, F.9.3) */
    printf("ldexp(0.75, -1074) = %.17g\n", ldexp(0.75, -1074));
    printf("ldexp(1.5, -1074) = %.17g\n", ldexp(1.5, -1074));
    return 0;
}
