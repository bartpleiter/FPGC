#include <stdio.h>
double modf(double, double *);
int main(void) {
    double i, f;
    f = modf(-3e23, &i);
    printf("%.17g %.17g\n", i, f);
    return 0;
}
