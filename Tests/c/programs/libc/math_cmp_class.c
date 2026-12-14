/* The comparison macros (C99 7.12.14) are false for equal values where they
   should be, isunordered only for a NaN; the classification macros (7.12.3) are macros and take
   float, double and long double. */
#include <math.h>
#include <stdio.h>

#if !defined(fpclassify) || !defined(isfinite) || !defined(isinf) || !defined(isnan) || !defined(isnormal) || !defined(signbit)
#error "the classification macros must be macros (C99 7.12.3)"
#endif

static void cmp(double x, double y) {
    printf("%d%d%d%d%d%d ", isgreater(x, y), isgreaterequal(x, y), isless(x, y), islessequal(x, y),
           islessgreater(x, y), isunordered(x, y));
}

int main(void) {
    volatile double z = 0.0;
    double nan = z / z, inf = 1.0 / z;
    float fs = 1e-40f, fn = 1.0f;
    long double ld = -2.0L;
    cmp(1.0, 1.0); cmp(1.0, 2.0); cmp(2.0, 1.0); cmp(nan, 1.0); cmp(1.0, nan); cmp(nan, nan);
    cmp(-0.0, 0.0); cmp(inf, inf); cmp(-inf, inf);
    printf("\n");
    printf("%d %d %d %d %d\n", fpclassify(fs) == FP_SUBNORMAL, fpclassify(fn) == FP_NORMAL,
           fpclassify(0.0f) == FP_ZERO, fpclassify(nan) == FP_NAN, fpclassify(inf) == FP_INFINITE);
    printf("%d %d %d %d\n", isnormal(fs), isnormal(fn), isfinite(ld), signbit(ld) != 0);
    printf("%d %d %d %d\n", isinf(-inf) != 0, isnan(nan) != 0, signbit(-0.0) != 0, signbit(-0.0f) != 0);
    printf("%d %d\n", isinf((float)inf) != 0, isnan((long double)nan) != 0);
    return 0;
}
