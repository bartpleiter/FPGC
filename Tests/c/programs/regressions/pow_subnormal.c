/* pow(10, -309): the result is subnormal (1e-309); b32's libm returns 0 (libc/math.c:594-614: the
   integer-exponent path squares 10 up to inf, then takes 1/inf). Also 10^-304 differs in the last digit. */
#include <stdio.h>
#include <math.h>
int main(void)
{
    printf("%.6g\n", pow(10.0, -309));
    printf("%.6g\n", pow(10.0, -300));
    printf("%.6g\n", 887277.0 * pow(10.0, -309));
    return 0;
}
