/* sin (libc/math.c): small angles, negatives, and the range
 * reduction at 100 and 1000 (a few ulp allowed there) */
#include <math.h>
#include <stdio.h>
int main(void)
{
    printf("%d %d %d %d\n",
        fabs(sin(0.5) - 0.479425538604203) < 1e-15,
        fabs(sin(-2.5) + 0.5984721441039565) < 1e-15,
        fabs(sin(100.0) + 0.5063656411097588) < 1e-12,
        fabs(sin(1000.0) - 0.8268795405320025) < 1e-12);
    return 0;
}
