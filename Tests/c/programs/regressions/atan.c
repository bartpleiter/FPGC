/* atan (libc/math.c): the ladder, 1/x above one, negatives */
#include <math.h>
#include <stdio.h>
int main(void)
{
    printf("%d %d %d %d\n",
        fabs(atan(0.5) - 0.4636476090008061) < 1e-15,
        fabs(atan(2.0) - 1.1071487177940904) < 1e-15,
        fabs(atan(-3.7) + 1.3068326031691921) < 1e-15,
        fabs(atan(1000000.0) - 1.5707953267948966) < 1e-15);
    return 0;
}
