/* tan (libc/math.c), the quadrant signs included */
#include <math.h>
#include <stdio.h>
int main(void)
{
    printf("%d %d %d %d\n",
        fabs(tan(0.3) - 0.30933624960962325) < 1e-15,
        fabs(tan(1.0) - 1.5574077246549023) < 1e-15,
        fabs(tan(-0.75) + 0.9315964599440725) < 1e-15,
        fabs(tan(100.0) + 0.5872139151569291) < 1e-12);
    return 0;
}
