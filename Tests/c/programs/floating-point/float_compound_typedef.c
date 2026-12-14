#include <stdio.h>
typedef float real;
typedef real vec2[2];
struct box { real lo, hi; };
real scale(const real *p, real k) { return p[0] * k; }
int main(void) {
    real *p = (real[]){ 0.1f, 0.2f };
    vec2 v = { 0.3f, 0.7f };
    struct box b = (struct box){ 0.1f, 2.5f };
    const real c = 0.1f;
    printf("p %.9g %.9g\n", (double)p[0], (double)p[1]);
    printf("v %.9g %.9g\n", (double)v[0], (double)v[1]);
    printf("b %.9g %.9g\n", (double)b.lo, (double)b.hi);
    printf("c %.9g %d\n", (double)c, (int)sizeof(vec2));
    printf("s %.9g\n", (double)scale(p, 3.0f));
    return 0;
}
