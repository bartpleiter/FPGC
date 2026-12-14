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
    chk("sin", 1e22, sin(1e22), -0.85220084976718879);
    chk("cos", 1e22, cos(1e22), 0.52321478539513899);
    chk("tan", 1e22, tan(1e22), -1.6287782256068988);
    chk("sin", 1e15, sin(1e15), 0.85827279317023586);
    chk("cos", -1e15, cos(-1e15), -0.51319373778697031);
    chk("sin", 1e300, sin(1e300), -0.81788191211590855);
    printf("big: %d of %d within 4 ulp\n", total - bad, total);
    return 0;
}
