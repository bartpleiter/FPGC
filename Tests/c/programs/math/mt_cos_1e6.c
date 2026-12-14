#include <stdio.h>
#include <math.h>
/* Values from glibc (gcc -m32); a result within 4 ulp passes. Prints the failures and a count. */
static int bad = 0, total = 0;
static void chk(const char *name, double arg, double r, double e) {
    double t = 4 * 2.220446049250313e-16 * fabs(e);
    total++;
    if (!(fabs(r - e) <= t)) {
        bad++;
        printf("%s(%.17g): got %.17g, want %.17g\n", name, arg, r, e);
    }
}
int main(void) {
    chk("cos", 1e6, cos(1e6), 0.93675212753314474);
    chk("sin", 1e6, sin(1e6), -0.34999350217129294);
    printf("cos 1e6: %d of %d within 4 ulp\n", total - bad, total);
    return 0;
}
