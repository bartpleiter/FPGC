/* exp2, expm1, log1p, log2, bounded, in double and float forms.
   Each row of a table is {x, y, hi, lo}, a reference value written as two hex doubles: hi + lo is
   the value computed on the host with long double (64 bits of mantissa), so it is about 117 bits.
   The result r of the libc function passes when |(r - hi) - lo| <= BOUND * ulp, where ulp is the
   unit in the last place of the reference's type at hi's binade: 2^(e-53) for double, 2^(e-24) for
   float, with frexp(hi) = m * 2^e. The bound is 1.0 ulp. Where hi is a power of two the ulp below
   it is half of this, so such a result is allowed up to twice as far. Arguments are the ones that
   catch the classic faults: expm1 and log1p of 1e-300 and 1e-17 (tiny: the argument itself), exp2 of 1023.5, -1022.5, -1074 (subnormal result), log2 of 1+1e-7, 1e300, 2^-1074.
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
/* the references: D_exp2 */
static const double D_exp2[][4] = {
    {0x1p-1, 0x0p+0, 0x1.6a09e667f3bcdp+0, -0x1.bep-54},
    {-0x1p-1, 0x0p+0, 0x1.6a09e667f3bcdp-1, -0x1.bep-55},
    {0x1.b7cdfd9d7bdbbp-34, 0x0p+0, 0x1.000000004c366p+0, -0x1.0cp-54},
    {0x1.ffcp+9, 0x0p+0, 0x1.6a09e667f3bcdp+1023, -0x1.bep+969},
    {-0x1.ff4p+9, 0x0p+0, 0x0.b504f333f9de6p-1022, 0x0p+0},
    {0x1.56e1fc2f8f359p-997, 0x0p+0, 0x1p+0, 0x0p+0},
    {-0x1.0c8p+10, 0x0p+0, 0x0.0000000000001p-1022, 0x0p+0},
    {0x1.9133333333333p+6, 0x0p+0, 0x1.3b2c47bff831ep+100, -0x1.5p+43},
};
/* the references: F_exp2 */
static const double F_exp2[][4] = {
    {0x1p-1, 0x0p+0, 0x1.6a09e667f3bcdp+0, -0x1.bep-54},
    {-0x1p-1, 0x0p+0, 0x1.6a09e667f3bcdp-1, -0x1.bep-55},
    {0x1.b7cdfep-34, 0x0p+0, 0x1.000000004c366p+0, -0x1.078p-54},
    {0x0p+0, 0x0p+0, 0x1p+0, 0x0p+0},
    {0x1.913334p+6, 0x0p+0, 0x1.3b2c73713297dp+100, -0x1.36p+44},
};
/* the references: D_expm1 */
static const double D_expm1[][4] = {
    {0x1.56e1fc2f8f359p-997, 0x0p+0, 0x1.56e1fc2f8f359p-997, 0x0p+0},
    {0x1.b7cdfd9d7bdbbp-34, 0x0p+0, 0x1.b7cdfd9dda4e3p-34, 0x1.0cp-88},
    {-0x1.b7cdfd9d7bdbbp-34, 0x0p+0, -0x1.b7cdfd9d1d693p-34, 0x1.0dp-88},
    {0x1p-1, 0x0p+0, 0x1.4c2531c3c0d38p-1, -0x1.b48p-55},
    {-0x1.28p+5, 0x0p+0, -0x1.fffffffffffffp-1, -0x1.dap-56},
    {0x1.4p+5, 0x0p+0, 0x1.a220d397972ebp+57, -0x1.f3p+3},
    {0x1.62d999999999ap+9, 0x0p+0, 0x1.d75ae7a50ee14p+1023, -0x1.a7p+968},
};
/* the references: F_expm1 */
static const double F_expm1[][4] = {
    {0x0p+0, 0x0p+0, 0x0p+0, 0x0p+0},
    {0x1.b7cdfep-34, 0x0p+0, 0x1.b7cdfe005e728p-34, 0x1.178p-88},
    {-0x1.b7cdfep-34, 0x0p+0, -0x1.b7cdfdffa18d8p-34, 0x1.17p-88},
    {0x1p-1, 0x0p+0, 0x1.4c2531c3c0d38p-1, -0x1.b48p-55},
    {-0x1.28p+5, 0x0p+0, -0x1.fffffffffffffp-1, -0x1.dap-56},
    {0x1.4p+5, 0x0p+0, 0x1.a220d397972ebp+57, -0x1.f3p+3},
};
/* the references: D_log1p */
static const double D_log1p[][4] = {
    {0x1.56e1fc2f8f359p-997, 0x0p+0, 0x1.56e1fc2f8f359p-997, 0x0p+0},
    {0x1.b7cdfd9d7bdbbp-34, 0x0p+0, 0x1.b7cdfd9d1d693p-34, -0x1.0c8p-88},
    {-0x1.b7cdfd9d7bdbbp-34, 0x0p+0, -0x1.b7cdfd9dda4e3p-34, -0x1.0c8p-88},
    {0x1.70ef54646d497p-57, 0x0p+0, 0x1.70ef54646d497p-57, -0x1.08p-114},
    {-0x1p-1, 0x0p+0, -0x1.62e42fefa39efp-1, -0x1.acp-56},
    {0x1.7e43c8800759cp+996, 0x0p+0, 0x1.5963447f87fb5p+9, 0x1.acp-46},
    {-0x1.ffffde7210be9p-1, 0x0p+0, -0x1.ba18a998fc064p+3, -0x1.118p-51},
};
/* the references: F_log1p */
static const double F_log1p[][4] = {
    {0x0p+0, 0x0p+0, 0x0p+0, 0x0p+0},
    {0x1.b7cdfep-34, 0x0p+0, 0x1.b7cdfdffa18d8p-34, -0x1.17p-88},
    {-0x1.b7cdfep-34, 0x0p+0, -0x1.b7cdfe005e728p-34, -0x1.178p-88},
    {0x1.70ef54p-57, 0x0p+0, 0x1.70ef54p-57, -0x1.08p-114},
    {-0x1p-1, 0x0p+0, -0x1.62e42fefa39efp-1, -0x1.acp-56},
    {-0x1.ffffdep-1, 0x0p+0, -0x1.b9ac98df8b708p+3, -0x1.72p-51},
};
/* the references: D_log2 */
static const double D_log2[][4] = {
    {0x1p-1, 0x0p+0, -0x1p+0, 0x0p+0},
    {0x1.56e1fc2f8f359p-997, 0x0p+0, -0x1.f24a09f1a8b89p+9, 0x1.1fp-46},
    {0x1p+10, 0x0p+0, 0x1.4p+3, 0x0p+0},
    {0x1.8p+1, 0x0p+0, 0x1.95c01a39fbd68p+0, 0x1.e8p-54},
    {0x1.7e43c8800759cp+996, 0x0p+0, 0x1.f24a09f1a8b89p+9, -0x1.1dp-46},
    {0x1.000001ad7f29bp+0, 0x0p+0, 0x1.35d0fea5fccb7p-23, 0x1.0bp-77},
    {0x1.fffffca501acbp-1, 0x0p+0, -0x1.35d100a8009b2p-23, -0x1.97p-78},
};
/* the references: F_log2 */
static const double F_log2[][4] = {
    {0x1p-1, 0x0p+0, -0x1p+0, 0x0p+0},
    {0x1p+10, 0x0p+0, 0x1.4p+3, 0x0p+0},
    {0x1.8p+1, 0x0p+0, 0x1.95c01a39fbd68p+0, 0x1.e8p-54},
    {0x1.000002p+0, 0x0p+0, 0x1.715474e163bb8p-23, -0x1.34p-77},
    {0x1.fffffcp-1, 0x0p+0, -0x1.715477c40ca82p-23, -0x1.4p-80},
};
int main(void) {
    VERIFY1(exp2, D_exp2, 53, 1.0);
    VERIFY1(exp2f, F_exp2, 24, 1.0);
    VERIFY1(expm1, D_expm1, 53, 1.0);
    VERIFY1(expm1f, F_expm1, 24, 1.0);
    VERIFY1(log1p, D_log1p, 53, 1.0);
    VERIFY1(log1pf, F_log1p, 24, 1.0);
    VERIFY1(log2, D_log2, 53, 1.0);
    VERIFY1(log2f, F_log2, 24, 1.0);
    printf("test 08 exp2, expm1, log1p, log2, bounded, in double and float forms: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
