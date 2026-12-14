#include <stdio.h>
#include <math.h>
int main(void) {
    int e = 0;
    double m;
    m = frexp(4.9406564584124654e-324, &e);
    printf("frexp(2^-1074) = %.17g, %d\n", m, e);
    m = frexp(-4.9406564584124654e-324, &e);
    printf("frexp(-2^-1074) = %.17g, %d\n", m, e);
    m = frexp(1.4821969375237396e-323, &e);
    printf("frexp(3*2^-1074) = %.17g, %d\n", m, e);
    return 0;
}
