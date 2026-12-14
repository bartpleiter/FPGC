#include <stdio.h>
#include <math.h>
/* C99 7.12.6.5: ldexp(x, 0) is x; the smallest subnormal stays itself. fmod uses ldexp(y, 0) */
int main(void) {
    printf("ldexp(4.9406564584124654e-324, 0) = %.17g\n", ldexp(4.9406564584124654e-324, 0));
    printf("ldexp(1e-310, 0) = %.17g\n", ldexp(1e-310, 0));
    return 0;
}
