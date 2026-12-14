/* the double forms of the existing functions, bounded.
   Each row of a table is {x, y, hi, lo}, a reference value written as two hex doubles: hi + lo is
   the value computed on the host with long double (64 bits of mantissa), so it is about 117 bits.
   The result r of the libc function passes when |(r - hi) - lo| <= BOUND * ulp, where ulp is the
   unit in the last place of the reference's type at hi's binade: 2^(e-53) for double, 2^(e-24) for
   float, with frexp(hi) = m * 2^e. The bound is 1.0 ulp (fmod: 0, it is exact). Where hi is a power of two the ulp below
   it is half of this, so such a result is allowed up to twice as far. Arguments are the ones that
   catch the classic faults: the same reference rows as the new functions: for sin, cos, tan at 1e10 and 1e-10; asin and acos at 0.999999 (near 1, cancellation); atan2 with a negative y; pow(0.1, 10); sinh and tanh of 1e-10 (tiny: cancellation), tanh of -2 and of 20 (saturation).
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
/* the references: D_sin */
static const double D_sin[][4] = {
    {0x1.999999999999ap-4, 0x0p+0, 0x1.98eaecb8bcb2cp-4, 0x1.c7p-59},
    {0x1p+0, 0x0p+0, 0x1.aed548f090ceep-1, 0x1.08p-59},
    {0x1.8p+1, 0x0p+0, 0x1.210386db6d55bp-3, 0x1.3c8p-57},
    {0x1.2a05f2p+33, 0x0p+0, -0x1.f334c7896a4e3p-2, -0x1.33p-56},
    {-0x1.4p+1, 0x0p+0, -0x1.326af0dcfcab1p-1, 0x1.fd8p-55},
    {0x1.b7cdfd9d7bdbbp-34, 0x0p+0, 0x1.b7cdfd9d7bdbbp-34, 0x0p+0},
    {0x1.9p+6, 0x0p+0, -0x1.03425b78c4db8p-1, -0x1.cp-59},
};
/* the references: D_cos */
static const double D_cos[][4] = {
    {0x1.999999999999ap-4, 0x0p+0, 0x1.fd712f9a817c1p-1, -0x1.fb8p-55},
    {0x1p+0, 0x0p+0, 0x1.14a280fb5068cp-1, -0x1.b7p-55},
    {0x1.8p+1, 0x0p+0, -0x1.fae04be85e5d2p-1, -0x1.84p-55},
    {0x1.2a05f2p+33, 0x0p+0, 0x1.bf098901c931ap-1, -0x1.f38p-55},
    {-0x1.4p+1, 0x0p+0, -0x1.9a2f7ef858b7dp-1, -0x1.58p-56},
    {0x1.b7cdfd9d7bdbbp-34, 0x0p+0, 0x1p+0, 0x0p+0},
    {0x1.9p+6, 0x0p+0, 0x1.b981dbf665fdfp-1, 0x1.9p-55},
};
/* the references: D_tan */
static const double D_tan[][4] = {
    {0x1.999999999999ap-4, 0x0p+0, 0x1.9af8877430b8p-4, 0x1.bcp-60},
    {0x1p+0, 0x0p+0, 0x1.8eb245cbee3a6p+0, -0x1.1dp-54},
    {0x1.8p+1, 0x0p+0, -0x1.23ef71254b86fp-3, -0x1.98p-60},
    {0x1.2a05f2p+33, 0x0p+0, -0x1.1de000f443f5p-1, -0x1.79p-55},
    {-0x1.4p+1, 0x0p+0, 0x1.7e79b4e00bb15p-1, -0x1.4d8p-55},
    {0x1.b7cdfd9d7bdbbp-34, 0x0p+0, 0x1.b7cdfd9d7bdbbp-34, 0x0p+0},
    {0x1.8p+0, 0x0p+0, 0x1.c33ed50b88777p+3, 0x1.698p-51},
};
/* the references: D_asin */
static const double D_asin[][4] = {
    {0x1.b7cdfd9d7bdbbp-34, 0x0p+0, 0x1.b7cdfd9d7bdbbp-34, 0x0p+0},
    {0x1p-1, 0x0p+0, 0x1.0c152382d7366p-1, -0x1.ee8p-55},
    {-0x1p-1, 0x0p+0, -0x1.0c152382d7366p-1, 0x1.ee8p-55},
    {0x1.ffffde7210be9p-1, 0x0p+0, 0x1.91c306b2c13adp+0, -0x1.fb8p-54},
    {-0x1p+0, 0x0p+0, -0x1.921fb54442d18p+0, -0x1.1a8p-54},
};
/* the references: D_acos */
static const double D_acos[][4] = {
    {0x1.b7cdfd9d7bdbbp-34, 0x0p+0, 0x1.921fb543d4dep+0, 0x1.408p-54},
    {0x1p-1, 0x0p+0, 0x1.0c152382d7366p+0, -0x1.ee8p-54},
    {-0x1p-1, 0x0p+0, 0x1.0c152382d7366p+1, -0x1.ee8p-53},
    {0x1.ffffde7210be9p-1, 0x0p+0, 0x1.72ba46065af16p-10, -0x1.228p-64},
    {-0x1p+0, 0x0p+0, 0x1.921fb54442d18p+1, 0x1.1a8p-53},
};
/* the references: D_atan */
static const double D_atan[][4] = {
    {0x1.56e1fc2f8f359p-997, 0x0p+0, 0x1.56e1fc2f8f359p-997, 0x0p+0},
    {0x1p+0, 0x0p+0, 0x1.921fb54442d18p-1, 0x1.1a8p-55},
    {0x1.2a05f2p+33, 0x0p+0, 0x1.921fb543d4dep+0, 0x1.408p-54},
    {-0x1p+1, 0x0p+0, -0x1.1b6e192ebbe44p+0, -0x1.b18p-54},
};
/* the references: D_atan2 */
static const double D_atan2[][4] = {
    {0x1p+1, 0x1p-1, 0x1.5368c951e9cfdp+0, -0x1.97p-54},
    {0x1.999999999999ap-4, 0x1.4p+3, 0x1.47ab48b1efb5ep-7, -0x1.628p-61},
    {-0x1.8p+1, 0x1p+1, -0x1.f730bd281f69bp-1, -0x1p-56},
    {0x1.cp+2, 0x1p+2, 0x1.0d38f2c5ba09fp+0, -0x1.bdp-54},
};
/* the references: D_exp */
static const double D_exp[][4] = {
    {0x1p-1, 0x0p+0, 0x1.a61298e1e069cp+0, -0x1.b4p-55},
    {-0x1p-1, 0x0p+0, 0x1.368b2fc6f960ap-1, -0x1.8p-61},
    {0x1.b7cdfd9d7bdbbp-34, 0x0p+0, 0x1.000000006df38p+0, -0x1.3p-57},
    {0x1.6p+6, 0x0p+0, 0x1.f1056dc7bf22dp+126, 0x1.efp+71},
    {-0x1.9p+6, 0x0p+0, 0x1.a8c1f14e2af5dp-145, -0x1.43p-199},
};
/* the references: D_log */
static const double D_log[][4] = {
    {0x1p-1, 0x0p+0, -0x1.62e42fefa39efp-1, -0x1.acp-56},
    {0x1.56e1fc2f8f359p-997, 0x0p+0, -0x1.5963447f87fb5p+9, -0x1.abp-46},
    {0x1.7e43c8800759cp+996, 0x0p+0, 0x1.5963447f87fb5p+9, 0x1.acp-46},
    {0x1.000001ad7f29bp+0, 0x0p+0, 0x1.ad7f2847b6492p-24, 0x1.d8p-80},
    {0x1.8p+1, 0x0p+0, 0x1.193ea7aad030bp+0, -0x1.a2p-54},
};
/* the references: D_log10 */
static const double D_log10[][4] = {
    {0x1.0624dd2f1a9fcp-10, 0x0p+0, -0x1.8p+1, 0x1.48p-57},
    {0x1.56e1fc2f8f359p-997, 0x0p+0, -0x1.2cp+8, 0x0p+0},
    {0x1.f4p+9, 0x0p+0, 0x1.8p+1, 0x1p-62},
    {0x1p+1, 0x0p+0, 0x1.34413509f79ffp-2, -0x1.9cp-59},
};
/* the references: D_pow */
static const double D_pow[][4] = {
    {0x1p+1, 0x1p-1, 0x1.6a09e667f3bcdp+0, -0x1.bep-54},
    {0x1.4p+3, -0x1.8p+1, 0x1.0624dd2f1a9fcp-10, -0x1.88p-66},
    {0x1.8p+0, 0x1.4p+1, 0x1.60b9fd68a4554p+1, 0x1.328p-53},
    {0x1.999999999999ap-4, 0x1.4p+3, 0x1.b7cdfd9d7bdbfp-34, 0x1.bp-93},
    {-0x1p+1, 0x1.8p+1, -0x1p+3, 0x0p+0},
};
/* the references: D_fmod */
static const double D_fmod[][4] = {
    {0x1.cp+2, 0x1p+2, 0x1.8p+1, 0x0p+0},
    {0x1.7e43c8800759cp+996, 0x1.8cccccccccccdp+1, 0x1.5343acf44ca16p+1, 0x0p+0},
    {-0x1.6p+2, 0x1p+1, -0x1.8p+0, 0x0p+0},
    {0x1.4f8b588e368f1p-17, 0x1.8p+1, 0x1.4f8b588e368f1p-17, 0x0p+0},
};
/* the references: D_sinh */
static const double D_sinh[][4] = {
    {0x1p-1, 0x0p+0, 0x1.0acd00fe63b97p-1, -0x1.aep-56},
    {-0x1p+1, 0x0p+0, -0x1.d03cf63b6e19fp+1, -0x1.bdp-53},
    {0x1.b7cdfd9d7bdbbp-34, 0x0p+0, 0x1.b7cdfd9d7bdbbp-34, 0x0p+0},
    {0x1.4p+4, 0x0p+0, 0x1.ceb088b68e804p+27, -0x1.bp-31},
};
/* the references: D_cosh */
static const double D_cosh[][4] = {
    {0x1p-1, 0x0p+0, 0x1.20ac1862ae8dp+0, 0x1.918p-54},
    {-0x1p+1, 0x0p+0, 0x1.e18fa0df2d9bcp+1, 0x1.4ap-54},
    {0x1.b7cdfd9d7bdbbp-34, 0x0p+0, 0x1p+0, 0x0p+0},
    {0x1.4p+4, 0x0p+0, 0x1.ceb088b68e804p+27, 0x1.6p-30},
};
/* the references: D_tanh */
static const double D_tanh[][4] = {
    {0x1p-1, 0x0p+0, 0x1.d9353d7568af3p-2, 0x1.938p-56},
    {-0x1p+1, 0x0p+0, -0x1.ed9505e1bc3d4p-1, 0x1.66p-56},
    {0x1.b7cdfd9d7bdbbp-34, 0x0p+0, 0x1.b7cdfd9d7bdbbp-34, -0x1p-97},
    {0x1.4p+4, 0x0p+0, 0x1p+0, -0x1.3ap-57},
};
int main(void) {
    VERIFY1(sin, D_sin, 53, 1.0);
    VERIFY1(cos, D_cos, 53, 1.0);
    VERIFY1(tan, D_tan, 53, 1.0);
    VERIFY1(asin, D_asin, 53, 1.0);
    VERIFY1(acos, D_acos, 53, 1.0);
    VERIFY1(atan, D_atan, 53, 1.0);
    VERIFY2(atan2, D_atan2, 53, 1.0);
    VERIFY1(exp, D_exp, 53, 1.0);
    VERIFY1(log, D_log, 53, 1.0);
    VERIFY1(log10, D_log10, 53, 1.0);
    VERIFY2(pow, D_pow, 53, 1.0);
    VERIFY2(fmod, D_fmod, 53, 0.0);
    VERIFY1(sinh, D_sinh, 53, 1.0);
    VERIFY1(cosh, D_cosh, 53, 1.0);
    VERIFY1(tanh, D_tanh, 53, 1.0);
    printf("test 14 the double forms of the existing functions, bounded (findings): %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
