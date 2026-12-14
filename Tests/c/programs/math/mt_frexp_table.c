#include <stdio.h>
#include <math.h>
static void show(double x) {
    int e = 12345;
    double m = frexp(x, &e);
    printf("frexp(%.17g) = %.17g, %d\n", x, m, e);
}
int main(void) {
    double v[] = { 0.0, -0.0, 1.0, -1.0, 0.5, 8.0, -3.0, 0.75, 1e300, -1e300,
                   4.9e-324, -4.9e-324, 2.2250738585072009e-308, 2.2250738585072e-308,
                   1e-310, 3 * 4.9e-324, 1.0 / 0.0, -1.0 / 0.0, 2251799813685248.5,
                   1.7976931348623157e308, 0.1, 1e-5 };
    int i, n = sizeof v / sizeof v[0];
    for (i = 0; i < n; i++) show(v[i]);
    return 0;
}
