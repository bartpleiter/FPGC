/* fabs (libc/math.c), with gcc's libm as the other side */
#include <math.h>
#include <stdio.h>
int main(void)
{
    printf("%d %d %d\n", fabs(-3.25) == 3.25, fabs(3.25) == 3.25,
        fabs(-0.0) == 0.0);
    return 0;
}
