#include <stdio.h>
#include <math.h>
/* C99 F.9.1.4: atan2 of zeros and infinities, with their signs (sign printed as 1 for minus). */
static void show(const char *name, double r) {
    if (r != r) printf("%s = nan\n", name);
    else printf("%s = %.17g sign %d\n", name, r, (1.0 / r) < 0.0 || r < 0.0);
}
int main(void) {
    double inf = 1.0 / 0.0, z = 0.0, nz = -0.0;
    show("atan2(+0, +0)", atan2(z, z));
    show("atan2(-0, +0)", atan2(nz, z));
    show("atan2(+0, -0)", atan2(z, nz));
    show("atan2(-0, -0)", atan2(nz, nz));
    show("atan2(+0, -1)", atan2(z, -1.0));
    show("atan2(-0, -1)", atan2(nz, -1.0));
    show("atan2(1, +0)", atan2(1.0, z));
    show("atan2(1, -0)", atan2(1.0, nz));
    show("atan2(-1, +0)", atan2(-1.0, z));
    show("atan2(+inf, +inf)", atan2(inf, inf));
    show("atan2(-inf, +inf)", atan2(-inf, inf));
    show("atan2(+inf, -inf)", atan2(inf, -inf));
    show("atan2(-inf, -inf)", atan2(-inf, -inf));
    show("atan2(+inf, 1)", atan2(inf, 1.0));
    show("atan2(-inf, 1)", atan2(-inf, 1.0));
    show("atan2(1, -inf)", atan2(1.0, -inf));
    show("atan2(-1, -inf)", atan2(-1.0, -inf));
    show("atan2(1, inf)", atan2(1.0, inf));
    return 0;
}
