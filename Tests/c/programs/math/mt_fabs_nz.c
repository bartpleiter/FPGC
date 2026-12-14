#include <stdio.h>
#include <math.h>
int main(void) {
    /* C99 F.9.3.3: fabs(-0) is +0; 1/fabs(-0) is +inf */
    double z = -0.0;
    printf("fabs(-0) = %.17g, 1/fabs = %.17g\n", fabs(z), 1.0 / fabs(z));
    return 0;
}
