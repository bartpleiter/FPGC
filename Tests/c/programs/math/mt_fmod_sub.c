#include <stdio.h>
#include <math.h>
int main(void) {
    /* subnormal operands: the remainder is exact, so gcc's glibc values are the answer */
    printf("%.17g\n", fmod(1e-320, 3e-321));
    printf("%.17g\n", fmod(4.9406564584124654e-324, 9.8813129168249309e-324));
    printf("%.17g\n", fmod(1e-300, 1e-310));
    return 0;
}
