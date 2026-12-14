#include <stdio.h>
#include <math.h>
int main(void) {
    /* a subnormal input scaled back up: 2^-1074 * 2^1074 is 1 */
    printf("ldexp(4.9406564584124654e-324, 1074) = %.17g\n", ldexp(4.9406564584124654e-324, 1074));
    printf("ldexp(4.9406564584124654e-324, 1100) = %.17g\n", ldexp(4.9406564584124654e-324, 1100));
    return 0;
}
