/* acosh, asinh, atanh, bounded, in double and float forms.
   Each row of a table is {x, y, hi, lo}, a reference value written as two hex doubles: hi + lo is
   the value computed on the host with long double (64 bits of mantissa), so it is about 117 bits.
   The result r of the libc function passes when |(r - hi) - lo| <= BOUND * ulp, where ulp is the
   unit in the last place of the reference's type at hi's binade: 2^(e-53) for double, 2^(e-24) for
   float, with frexp(hi) = m * 2^e. The bound is 1.0 ulp. Where hi is a power of two the ulp below
   it is half of this, so such a result is allowed up to twice as far. Arguments are the ones that
   catch the classic faults: acosh near 1 (1+1e-15, 1+1e-10: cancellation), asinh of 1e-300 and 1e-10 (tiny), 1e300 (overflow of x*x), atanh near 1 (0.99999999) and near 0.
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
/* the references: D_acosh */
static const double D_acosh[][4] = {
    {0x1.000000006df38p+0, 0x0p+0, 0x1.da880667f3b17p-17, -0x1.acp-72},
    {0x1p+0, 0x0p+0, 0x0p+0, 0x0p+0},
    {0x1p+1, 0x0p+0, 0x1.5124271980435p+0, -0x1.9p-54},
    {0x1.2a05f2p+33, 0x0p+0, 0x1.7b810429a7c2ap+4, 0x1.75p-50},
    {0x1.8p+0, 0x0p+0, 0x1.ecc2caec5160ap-1, -0x1.ac8p-55},
    {0x1.7e43c8800759cp+996, 0x0p+0, 0x1.59bbfd8b83e44p+9, -0x1.3bp-45},
    {0x1.0000000000005p+0, 0x0p+0, 0x1.94c583ada5b52p-25, -0x1.6ap-81},
};
/* the references: F_acosh */
static const double F_acosh[][4] = {
    {0x1p+0, 0x0p+0, 0x0p+0, 0x0p+0},
    {0x1p+0, 0x0p+0, 0x0p+0, 0x0p+0},
    {0x1p+1, 0x0p+0, 0x1.5124271980435p+0, -0x1.9p-54},
    {0x1.2a05f2p+33, 0x0p+0, 0x1.7b810429a7c2ap+4, 0x1.75p-50},
    {0x1.8p+0, 0x0p+0, 0x1.ecc2caec5160ap-1, -0x1.ac8p-55},
    {0x1p+0, 0x0p+0, 0x0p+0, 0x0p+0},
};
/* the references: D_asinh */
static const double D_asinh[][4] = {
    {0x1.56e1fc2f8f359p-997, 0x0p+0, 0x1.56e1fc2f8f359p-997, 0x0p+0},
    {0x1.b7cdfd9d7bdbbp-34, 0x0p+0, 0x1.b7cdfd9d7bdbbp-34, 0x0p+0},
    {-0x1.b7cdfd9d7bdbbp-34, 0x0p+0, -0x1.b7cdfd9d7bdbbp-34, 0x0p+0},
    {0x1p+0, 0x0p+0, 0x1.c34366179d427p-1, -0x1.9fp-56},
    {-0x1p+1, 0x0p+0, -0x1.719218313d087p+0, -0x1.7dp-55},
    {0x1.7e43c8800759cp+996, 0x0p+0, 0x1.59bbfd8b83e44p+9, -0x1.3bp-45},
    {0x1p-1, 0x0p+0, 0x1.ecc2caec5160ap-2, -0x1.adp-56},
};
/* the references: F_asinh */
static const double F_asinh[][4] = {
    {0x0p+0, 0x0p+0, 0x0p+0, 0x0p+0},
    {0x1.b7cdfep-34, 0x0p+0, 0x1.b7cdfep-34, 0x0p+0},
    {-0x1.b7cdfep-34, 0x0p+0, -0x1.b7cdfep-34, 0x0p+0},
    {0x1p+0, 0x0p+0, 0x1.c34366179d427p-1, -0x1.9fp-56},
    {-0x1p+1, 0x0p+0, -0x1.719218313d087p+0, -0x1.7dp-55},
    {0x1p-1, 0x0p+0, 0x1.ecc2caec5160ap-2, -0x1.adp-56},
};
/* the references: D_atanh */
static const double D_atanh[][4] = {
    {0x1.56e1fc2f8f359p-997, 0x0p+0, 0x1.56e1fc2f8f359p-997, 0x0p+0},
    {0x1p-1, 0x0p+0, 0x1.193ea7aad030bp-1, -0x1.a2p-55},
    {-0x1p-1, 0x0p+0, -0x1.193ea7aad030bp-1, 0x1.a2p-55},
    {0x1.ffffde7210be9p-1, 0x0p+0, 0x1.d046eb8b86c1cp+2, 0x1.0ap-53},
    {-0x1.ffffffaa19c47p-1, 0x0p+0, -0x1.31d23d382188ep+3, -0x1.8ap-53},
    {0x1.b7cdfd9d7bdbbp-34, 0x0p+0, 0x1.b7cdfd9d7bdbbp-34, 0x0p+0},
};
/* the references: F_atanh */
static const double F_atanh[][4] = {
    {0x0p+0, 0x0p+0, 0x0p+0, 0x0p+0},
    {0x1p-1, 0x0p+0, 0x1.193ea7aad030bp-1, -0x1.a2p-55},
    {-0x1p-1, 0x0p+0, -0x1.193ea7aad030bp-1, 0x1.a2p-55},
    {0x1.ffffdep-1, 0x0p+0, 0x1.cfdadace85a5fp+2, 0x1.fcp-55},
    {0x1.b7cdfep-34, 0x0p+0, 0x1.b7cdfep-34, 0x0p+0},
};
int main(void) {
    VERIFY1(acosh, D_acosh, 53, 1.0);
    VERIFY1(acoshf, F_acosh, 24, 1.0);
    VERIFY1(asinh, D_asinh, 53, 1.0);
    VERIFY1(asinhf, F_asinh, 24, 1.0);
    VERIFY1(atanh, D_atanh, 53, 1.0);
    VERIFY1(atanhf, F_atanh, 24, 1.0);
    printf("test 09 acosh, asinh, atanh, bounded, in double and float forms: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
