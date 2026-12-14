#include <stdio.h>
#include <math.h>
/* C99 F.9.4.4: pow(1, y) is 1 for any y, even NaN; pow(x, 0) is 1 for any x, even NaN;
   pow(-1, +-inf) is 1 */
static void show(const char *name, double r) {
    if (r != r) printf("%s = nan\n", name);
    else printf("%s = %.17g\n", name, r);
}
int main(void) {
    double nan = 0.0 / 0.0, inf = 1.0 / 0.0;
    show("pow(1, nan)", pow(1.0, nan));
    show("pow(nan, 0)", pow(nan, 0.0));
    show("pow(-1, inf)", pow(-1.0, inf));
    show("pow(-1, -inf)", pow(-1.0, -inf));
    return 0;
}
