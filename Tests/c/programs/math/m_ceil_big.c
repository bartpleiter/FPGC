#include <stdio.h>
#include <math.h>
int main(void) {
    printf("%.17g\n", ceil(-3e23));
    printf("%.17g\n", ceil(3e23));
    printf("%.17g\n", ceil(1e19));
    printf("%.17g\n", ceil(-1e19));
    printf("%.17g\n", ceil(1e300));
    printf("%.17g\n", floor(-3e23));
    printf("%.17g\n", floor(1e300));
    return 0;
}
