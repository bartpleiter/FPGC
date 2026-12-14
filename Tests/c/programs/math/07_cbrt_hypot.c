/* cbrt and hypot, bounded, in double and float forms.
   Each row of a table is {x, y, hi, lo}, a reference value written as two hex doubles: hi + lo is
   the value computed on the host with long double (64 bits of mantissa), so it is about 117 bits.
   The result r of the libc function passes when |(r - hi) - lo| <= BOUND * ulp, where ulp is the
   unit in the last place of the reference's type at hi's binade: 2^(e-53) for double, 2^(e-24) for
   float, with frexp(hi) = m * 2^e. The bound is 1.0 ulp. Where hi is a power of two the ulp below
   it is half of this, so such a result is allowed up to twice as far. Arguments are the ones that
   catch the classic faults: cbrt of 1e-320 (subnormal), 1e300, -8; hypot of 1e300 twice (no overflow), 5e-324 twice, 1e-200 and 3e-200.
   Printed: FAIL lines (the argument, the result and the reference). Exit status 1 if there is any. */
#include <math.h>
#include <stdio.h>

static int bad;

/* r is within bound ulps of hi + lo, where ulp = 2^(e - mant) for hi = m * 2^e (0.5 <= m < 1) */
static int within(double r, double hi, double lo, int mant, double bound) {
    int e;
    if (hi != hi) return r != r;
    if (hi - hi != 0) return r == hi;                  /* an infinite reference */
    if (hi == 0) return r == 0;
    frexp(hi, &e);
    return fabs((r - hi) - lo) <= bound * ldexp(1.0, e - mant);
}

#define NROWS(t) ((int)(sizeof(t) / sizeof((t)[0])))
#define VERIFY1(fn, tab, mant, bound) do { int i_; for (i_ = 0; i_ < NROWS(tab); i_++) { \
    double r_ = fn(tab[i_][0]); if (!within(r_, tab[i_][2], tab[i_][3], mant, bound)) { \
    printf("FAIL %s(%a) = %a, want %a + %a\n", #fn, tab[i_][0], r_, tab[i_][2], tab[i_][3]); bad++; } } \
    printf("%s: %d cases\n", #fn, NROWS(tab)); } while (0)
#define VERIFY2(fn, tab, mant, bound) do { int i_; for (i_ = 0; i_ < NROWS(tab); i_++) { \
    double r_ = fn(tab[i_][0], tab[i_][1]); if (!within(r_, tab[i_][2], tab[i_][3], mant, bound)) { \
    printf("FAIL %s(%a, %a) = %a, want %a + %a\n", #fn, tab[i_][0], tab[i_][1], r_, tab[i_][2], tab[i_][3]); bad++; } } \
    printf("%s: %d cases\n", #fn, NROWS(tab)); } while (0)
/* the references: D_cbrt */
static const double D_cbrt[][4] = {
    {0x1.56e1fc2f8f359p-997, 0x0p+0, 0x1.bff2ee48e053p-333, -0x1.78p-389},
    {0x0.00000000007e8p-1022, 0x0p+0, 0x1.94c7f15ef7ddfp-355, 0x1.e9p-410},
    {-0x1p+3, 0x0p+0, -0x1p+1, 0x0p+0},
    {0x1.bp+4, 0x0p+0, 0x1.8p+1, 0x0p+0},
    {0x1.7e43c8800759cp+996, 0x0p+0, 0x1.249ad2594c37dp+332, 0x1.1p+273},
    {0x1.999999999999ap-4, 0x0p+0, 0x1.db4c7760bcff3p-2, -0x1.7e8p-56},
    {0x1p+1, 0x0p+0, 0x1.428a2f98d728bp+0, -0x1.dep-56},
};
/* the references: F_cbrt */
static const double F_cbrt[][4] = {
    {0x0p+0, 0x0p+0, 0x0p+0, 0x0p+0},
    {0x0p+0, 0x0p+0, 0x0p+0, 0x0p+0},
    {-0x1p+3, 0x0p+0, -0x1p+1, 0x0p+0},
    {0x1.bp+4, 0x0p+0, 0x1.8p+1, 0x0p+0},
    {0x1.99999ap-4, 0x0p+0, 0x1.db4c778858b3cp-2, 0x1.a4p-58},
    {0x1p+1, 0x0p+0, 0x1.428a2f98d728bp+0, -0x1.dep-56},
};
/* the references: D_hypot */
static const double D_hypot[][4] = {
    {0x1.7e43c8800759cp+996, 0x1.7e43c8800759cp+996, 0x1.0e4d50f99b211p+997, -0x1.3cp+942},
    {0x1.8p+1, 0x1p+2, 0x1.4p+2, 0x0p+0},
    {0x1.56e1fc2f8f359p-997, 0x1.56e1fc2f8f359p-997, 0x1.e4e8d12762225p-997, 0x0.0000000bdp-1022},
    {0x1.999999999999ap-4, 0x1.999999999999ap-3, 0x1.c9f25c5bfeddap-3, -0x1.608p-57},
    {0x0.0000000000001p-1022, 0x0.0000000000001p-1022, 0x0.0000000000001p-1022, 0x0p+0},
    {0x1.8p+0, 0x1.2p+1, 0x1.5a22073490377p+1, -0x1.ddp-53},
    {0x1.87e92154ef7acp-665, 0x1.25eed8ffb39c1p-663, 0x1.35d5244b69495p-663, -0x1.2a8p-717},
};
/* the references: F_hypot */
static const double F_hypot[][4] = {
    {0x1.8p+1, 0x1p+2, 0x1.4p+2, 0x0p+0},
    {0x0p+0, 0x0p+0, 0x0p+0, 0x0p+0},
    {0x1.99999ap-4, 0x1.99999ap-3, 0x1.c9f25cce7b74bp-3, -0x1.6a8p-57},
    {0x0p+0, 0x0p+0, 0x0p+0, 0x0p+0},
    {0x1.8p+0, 0x1.2p+1, 0x1.5a22073490377p+1, -0x1.ddp-53},
    {0x0p+0, 0x0p+0, 0x0p+0, 0x0p+0},
};
int main(void) {
    VERIFY1(cbrt, D_cbrt, 53, 1.0);
    VERIFY1(cbrtf, F_cbrt, 24, 1.0);
    VERIFY2(hypot, D_hypot, 53, 1.0);
    VERIFY2(hypotf, F_hypot, 24, 1.0);
    printf("test 07 cbrt and hypot, bounded, in double and float forms: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
