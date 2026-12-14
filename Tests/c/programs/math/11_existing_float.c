/* the float forms of the existing functions, bounded.
   Each row of a table is {x, y, hi, lo}, a reference value written as two hex doubles: hi + lo is
   the value computed on the host with long double (64 bits of mantissa), so it is about 117 bits.
   The result r of the libc function passes when |(r - hi) - lo| <= BOUND * ulp, where ulp is the
   unit in the last place of the reference's type at hi's binade: 2^(e-53) for double, 2^(e-24) for
   float, with frexp(hi) = m * 2^e. The bound is 1.0 ulp of float (fmodf: 0, it is exact). Where hi is a power of two the ulp below
   it is half of this, so such a result is allowed up to twice as far. Arguments are the ones that
   catch the classic faults: the arguments of the double tables of the existing functions, rounded to float: 1e10 (sin, cos, tan), 1.5 (tan near pi/2), pow and atan2 with negative and fractional arguments, fmod of 1e300 by 3.1 (exact).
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
/* the references: F_sin */
static const double F_sin[][4] = {
    {0x1.99999ap-4, 0x0p+0, 0x1.98eaed1ea022bp-4, -0x1.cf8p-58},
    {0x1p+0, 0x0p+0, 0x1.aed548f090ceep-1, 0x1.08p-59},
    {0x1.8p+1, 0x0p+0, 0x1.210386db6d55bp-3, 0x1.3c8p-57},
    {0x1.2a05f2p+33, 0x0p+0, -0x1.f334c7896a4e3p-2, -0x1.33p-56},
    {-0x1.4p+1, 0x0p+0, -0x1.326af0dcfcab1p-1, 0x1.fd8p-55},
    {0x1.b7cdfep-34, 0x0p+0, 0x1.b7cdfep-34, 0x0p+0},
    {0x1.9p+6, 0x0p+0, -0x1.03425b78c4db8p-1, -0x1.cp-59},
};
/* the references: F_cos */
static const double F_cos[][4] = {
    {0x1.99999ap-4, 0x0p+0, 0x1.fd712f993a59bp-1, 0x1.04p-57},
    {0x1p+0, 0x0p+0, 0x1.14a280fb5068cp-1, -0x1.b7p-55},
    {0x1.8p+1, 0x0p+0, -0x1.fae04be85e5d2p-1, -0x1.84p-55},
    {0x1.2a05f2p+33, 0x0p+0, 0x1.bf098901c931ap-1, -0x1.f38p-55},
    {-0x1.4p+1, 0x0p+0, -0x1.9a2f7ef858b7dp-1, -0x1.58p-56},
    {0x1.b7cdfep-34, 0x0p+0, 0x1p+0, 0x0p+0},
    {0x1.9p+6, 0x0p+0, 0x1.b981dbf665fdfp-1, 0x1.9p-55},
};
/* the references: F_tan */
static const double F_tan[][4] = {
    {0x1.99999ap-4, 0x0p+0, 0x1.9af887db9f053p-4, -0x1p-67},
    {0x1p+0, 0x0p+0, 0x1.8eb245cbee3a6p+0, -0x1.1dp-54},
    {0x1.8p+1, 0x0p+0, -0x1.23ef71254b86fp-3, -0x1.98p-60},
    {0x1.2a05f2p+33, 0x0p+0, -0x1.1de000f443f5p-1, -0x1.79p-55},
    {-0x1.4p+1, 0x0p+0, 0x1.7e79b4e00bb15p-1, -0x1.4d8p-55},
    {0x1.b7cdfep-34, 0x0p+0, 0x1.b7cdfep-34, 0x0p+0},
    {0x1.8p+0, 0x0p+0, 0x1.c33ed50b88777p+3, 0x1.698p-51},
};
/* the references: F_asin */
static const double F_asin[][4] = {
    {0x1.b7cdfep-34, 0x0p+0, 0x1.b7cdfep-34, 0x0p+0},
    {0x1p-1, 0x0p+0, 0x1.0c152382d7366p-1, -0x1.ee8p-55},
    {-0x1p-1, 0x0p+0, -0x1.0c152382d7366p-1, 0x1.ee8p-55},
    {0x1.ffffdep-1, 0x0p+0, 0x1.91c269af87d7ep+0, 0x1.fp-56},
    {-0x1p+0, 0x0p+0, -0x1.921fb54442d18p+0, -0x1.1a8p-54},
};
/* the references: F_acos */
static const double F_acos[][4] = {
    {0x1.b7cdfep-34, 0x0p+0, 0x1.921fb543d4dep+0, 0x1.3a8p-54},
    {0x1p-1, 0x0p+0, 0x1.0c152382d7366p+0, -0x1.ee8p-54},
    {-0x1p-1, 0x0p+0, 0x1.0c152382d7366p+1, -0x1.ee8p-53},
    {0x1.ffffdep-1, 0x0p+0, 0x1.752e52ebe689ep-10, 0x1.43p-65},
    {-0x1p+0, 0x0p+0, 0x1.921fb54442d18p+1, 0x1.1a8p-53},
};
/* the references: F_atan */
static const double F_atan[][4] = {
    {0x0p+0, 0x0p+0, 0x0p+0, 0x0p+0},
    {0x1p+0, 0x0p+0, 0x1.921fb54442d18p-1, 0x1.1a8p-55},
    {0x1.2a05f2p+33, 0x0p+0, 0x1.921fb543d4dep+0, 0x1.408p-54},
    {-0x1p+1, 0x0p+0, -0x1.1b6e192ebbe44p+0, -0x1.b18p-54},
};
/* the references: F_atan2 */
static const double F_atan2[][4] = {
    {0x1p+1, 0x1p-1, 0x1.5368c951e9cfdp+0, -0x1.97p-54},
    {0x1.99999ap-4, 0x1.4p+3, 0x1.47ab4903d9222p-7, 0x1.6cp-62},
    {-0x1.8p+1, 0x1p+1, -0x1.f730bd281f69bp-1, -0x1p-56},
    {0x1.cp+2, 0x1p+2, 0x1.0d38f2c5ba09fp+0, -0x1.bdp-54},
};
/* the references: F_exp */
static const double F_exp[][4] = {
    {0x1p-1, 0x0p+0, 0x1.a61298e1e069cp+0, -0x1.b4p-55},
    {-0x1p-1, 0x0p+0, 0x1.368b2fc6f960ap-1, -0x1.8p-61},
    {0x1.b7cdfep-34, 0x0p+0, 0x1.000000006df38p+0, -0x1p-57},
    {0x1.6p+6, 0x0p+0, 0x1.f1056dc7bf22dp+126, 0x1.efp+71},
};
/* the references: F_log */
static const double F_log[][4] = {
    {0x1p-1, 0x0p+0, -0x1.62e42fefa39efp-1, -0x1.acp-56},
    {0x1.000002p+0, 0x0p+0, 0x1.fffffe000002bp-24, -0x1.55p-78},
    {0x1.8p+1, 0x0p+0, 0x1.193ea7aad030bp+0, -0x1.a2p-54},
};
/* the references: F_log10 */
static const double F_log10[][4] = {
    {0x1.0624dep-10, 0x0p+0, -0x1.7fffffd3b3b3ep+1, -0x1.fc8p-53},
    {0x1.f4p+9, 0x0p+0, 0x1.8p+1, 0x1p-62},
    {0x1p+1, 0x0p+0, 0x1.34413509f79ffp-2, -0x1.9cp-59},
};
/* the references: F_pow */
static const double F_pow[][4] = {
    {0x1p+1, 0x1p-1, 0x1.6a09e667f3bcdp+0, -0x1.bep-54},
    {0x1.4p+3, -0x1.8p+1, 0x1.0624dd2f1a9fcp-10, -0x1.88p-66},
    {0x1.8p+0, 0x1.4p+1, 0x1.60b9fd68a4554p+1, 0x1.328p-53},
    {0x1.99999ap-4, 0x1.4p+3, 0x1.b7ce01e8feda9p-34, -0x1.768p-88},
    {-0x1p+1, 0x1.8p+1, -0x1p+3, 0x0p+0},
};
/* the references: F_fmod */
static const double F_fmod[][4] = {
    {0x1.cp+2, 0x1p+2, 0x1.8p+1, 0x0p+0},
    {-0x1.6p+2, 0x1p+1, -0x1.8p+0, 0x0p+0},
    {0x1.4f8b58p-17, 0x1.8p+1, 0x1.4f8b58p-17, 0x0p+0},
};
/* the references: F_sinh */
static const double F_sinh[][4] = {
    {0x1p-1, 0x0p+0, 0x1.0acd00fe63b97p-1, -0x1.aep-56},
    {-0x1p+1, 0x0p+0, -0x1.d03cf63b6e19fp+1, -0x1.bdp-53},
    {0x1.b7cdfep-34, 0x0p+0, 0x1.b7cdfep-34, 0x0p+0},
    {0x1.4p+4, 0x0p+0, 0x1.ceb088b68e804p+27, -0x1.bp-31},
};
/* the references: F_cosh */
static const double F_cosh[][4] = {
    {0x1p-1, 0x0p+0, 0x1.20ac1862ae8dp+0, 0x1.918p-54},
    {-0x1p+1, 0x0p+0, 0x1.e18fa0df2d9bcp+1, 0x1.4ap-54},
    {0x1.b7cdfep-34, 0x0p+0, 0x1p+0, 0x0p+0},
    {0x1.4p+4, 0x0p+0, 0x1.ceb088b68e804p+27, 0x1.6p-30},
};
/* the references: F_tanh */
static const double F_tanh[][4] = {
    {0x1p-1, 0x0p+0, 0x1.d9353d7568af3p-2, 0x1.938p-56},
    {-0x1p+1, 0x0p+0, -0x1.ed9505e1bc3d4p-1, 0x1.66p-56},
    {0x1.b7cdfep-34, 0x0p+0, 0x1.b7cdfep-34, 0x1p-97},
    {0x1.4p+4, 0x0p+0, 0x1p+0, -0x1.3ap-57},
};
#define CHECK(name, got, want) do { if ((double)(got) != (double)(want)) { \
    printf("FAIL %s: got %.17g, want %.17g\n", name, (double)(got), (double)(want)); bad++; } } while (0)

int main(void) {
    int e;
    float ipf;
    VERIFY1(sinf, F_sin, 24, 1.0);
    VERIFY1(cosf, F_cos, 24, 1.0);
    VERIFY1(tanf, F_tan, 24, 1.0);
    VERIFY1(asinf, F_asin, 24, 1.0);
    VERIFY1(acosf, F_acos, 24, 1.0);
    VERIFY1(atanf, F_atan, 24, 1.0);
    VERIFY2(atan2f, F_atan2, 24, 1.0);
    VERIFY1(expf, F_exp, 24, 1.0);
    VERIFY1(logf, F_log, 24, 1.0);
    VERIFY1(log10f, F_log10, 24, 1.0);
    VERIFY2(powf, F_pow, 24, 1.0);
    VERIFY2(fmodf, F_fmod, 24, 0.0);
    VERIFY1(sinhf, F_sinh, 24, 1.0);
    VERIFY1(coshf, F_cosh, 24, 1.0);
    VERIFY1(tanhf, F_tanh, 24, 1.0);
    /* the float forms of the functions that are exact: fabs, floor, ceil, sqrt, frexp, ldexp, modf */
    CHECK("fabsf(-2.5)", fabsf(-2.5f), 2.5f);
    CHECK("floorf(-0.5)", floorf(-0.5f), -1.0f);
    CHECK("ceilf(-0.5)", ceilf(-0.5f), -0.0f);
    CHECK("sqrtf(2.25)", sqrtf(2.25f), 1.5f);
    CHECK("sqrtf(2)", sqrtf(2.0f), 0x1.6a09e6p+0f);      /* correctly rounded */
    CHECK("frexpf(12,&e)", frexpf(12.0f, &e), 0.75f);
    CHECK("frexpf(12,&e) exponent", e, 4);
    CHECK("ldexpf(0.75,4)", ldexpf(0.75f, 4), 12.0f);
    CHECK("modff(-2.5,&ipf)", modff(-2.5f, &ipf), -0.5f);
    CHECK("modff integral part", ipf, -2.0f);
    printf("test 11 the float forms of the existing functions, bounded: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
