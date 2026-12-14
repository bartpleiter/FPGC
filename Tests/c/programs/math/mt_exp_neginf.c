#include <stdio.h>
#include <math.h>
int main(void) {
    /* C99 F.9.3.1: exp(-inf) is +0 */
    double r = exp(-1.0 / 0.0);
    printf("exp(-inf) = %.17g\n", r);
    printf("exp(-inf) is zero %d\n", r == 0.0);
    return 0;
}
