/* erf, erfc, lgamma, tgamma, bounded, in double and float forms.
   Each row of a table is {x, y, hi, lo}, a reference value written as two hex doubles: hi + lo is
   the value computed on the host with long double (64 bits of mantissa), so it is about 117 bits.
   The result r of the libc function passes when |(r - hi) - lo| <= BOUND * ulp, where ulp is the
   unit in the last place of the reference's type at hi's binade: 2^(e-53) for double, 2^(e-24) for
   float, with frexp(hi) = m * 2^e. The bound is 1.0 ulp. Where hi is a power of two the ulp below
   it is half of this, so such a result is allowed up to twice as far. Arguments are the ones that
   catch the classic faults: erfc of 10, 20, 26.5 (tiny results) and -1; erf of 1e-300 (tiny) and 6.0 (near 1); lgamma of 2.0 (a zero, result 0), 1.0000001 (near the zero at 1), 1.4616321449683623 (near its minimum), -2.5, 0.1; tgamma of 170.5 (large) and -1.5 (negative).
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
/* the references: D_erf */
static const double D_erf[][4] = {
    {0x1.999999999999ap-4, 0x0p+0, 0x1.cca5ea24fb334p-4, 0x1.1p-60},
    {0x1p-1, 0x0p+0, 0x1.0a7ef5c18edd2p-1, 0x1.5ep-56},
    {0x1p+0, 0x0p+0, 0x1.af767a741088bp-1, -0x1.cap-56},
    {0x1.4p+1, 0x0p+0, 0x1.ffcaa8f4c9beap-1, 0x1.b1p-55},
    {-0x1.8p+1, 0x0p+0, -0x1.fffd1ac4135f9p-1, -0x1.ee8p-55},
    {0x1.799999999999ap+2, 0x0p+0, 0x1.fffffffffffffp-1, 0x1.69p-55},
    {0x1.8p+2, 0x0p+0, 0x1p+0, -0x1.8dp-56},
    {0x1.56e1fc2f8f359p-997, 0x0p+0, 0x1.82e6d98711d3ap-997, -0x0.00000002e4p-1022},
};
/* the references: F_erf */
static const double F_erf[][4] = {
    {0x1.99999ap-4, 0x0p+0, 0x1.cca5ea9760a8cp-4, -0x1.4p-65},
    {0x1p-1, 0x0p+0, 0x1.0a7ef5c18edd2p-1, 0x1.5ep-56},
    {0x1p+0, 0x0p+0, 0x1.af767a741088bp-1, -0x1.cap-56},
    {0x1.4p+1, 0x0p+0, 0x1.ffcaa8f4c9beap-1, 0x1.b1p-55},
    {-0x1.8p+1, 0x0p+0, -0x1.fffd1ac4135f9p-1, -0x1.ee8p-55},
    {0x1.79999ap+2, 0x0p+0, 0x1.fffffffffffffp-1, 0x1.69p-55},
    {0x1.8p+2, 0x0p+0, 0x1p+0, -0x1.8dp-56},
    {0x0p+0, 0x0p+0, 0x0p+0, 0x0p+0},
};
/* the references: D_erfc */
static const double D_erfc[][4] = {
    {0x1p-1, 0x0p+0, 0x1.eb02147ce245cp-2, -0x1.5e8p-56},
    {0x1p+0, 0x0p+0, 0x1.4226162fbddd5p-3, -0x1.b4p-59},
    {0x1.4p+1, 0x0p+0, 0x1.aab859b20ac9ep-12, 0x1.89p-66},
    {0x1.4p+2, 0x0p+0, 0x1.b0c1a759f7739p-40, -0x1.b28p-94},
    {0x1.4p+3, 0x0p+0, 0x1.7d8a7f2a8a2dp-149, -0x1.8b8p-203},
    {0x1.4p+4, 0x0p+0, 0x1.b54f244df93dfp-583, -0x1.6dp-637},
    {0x1.a8p+4, 0x0p+0, 0x1.3df6725a60cf5p-1019, 0x0.0000000000001p-1022},
    {-0x1p+0, 0x0p+0, 0x1.d7bb3d3a08445p+0, 0x1.8d8p-54},
};
/* the references: F_erfc */
static const double F_erfc[][4] = {
    {0x1p-1, 0x0p+0, 0x1.eb02147ce245cp-2, -0x1.5e8p-56},
    {0x1p+0, 0x0p+0, 0x1.4226162fbddd5p-3, -0x1.b4p-59},
    {0x1.4p+1, 0x0p+0, 0x1.aab859b20ac9ep-12, 0x1.89p-66},
    {0x1.4p+2, 0x0p+0, 0x1.b0c1a759f7739p-40, -0x1.b28p-94},
    {-0x1p+0, 0x0p+0, 0x1.d7bb3d3a08445p+0, 0x1.8d8p-54},
};
/* the references: D_lgamma */
static const double D_lgamma[][4] = {
    {0x1p-1, 0x0p+0, 0x1.250d048e7a1bdp-1, 0x1.7cp-58},
    {0x1.8p+0, 0x0p+0, -0x1.eeb95b094c191p-4, -0x1.348p-58},
    {0x1p+1, 0x0p+0, 0x0p+0, 0x0p+0},
    {0x1.8p+1, 0x0p+0, 0x1.62e42fefa39efp-1, 0x1.acp-56},
    {0x1.999999999999ap-4, 0x0p+0, 0x1.2058e35f3deeep+1, -0x1.7bp-54},
    {-0x1p-1, 0x0p+0, 0x1.43f89a3f0edd6p+0, 0x1.06p-55},
    {0x1.4p+3, 0x0p+0, 0x1.99a8921a7f7cfp+3, 0x1.2c8p-51},
    {0x1.9p+6, 0x0p+0, 0x1.67225b4879462p+8, 0x1.68p-50},
    {0x1.762d86356be3fp+0, 0x0p+0, -0x1.f19b9bcc38a42p-4, 0x1.f1p-59},
    {-0x1.4p+1, 0x0p+0, -0x1.ccbf9f5ed0f16p-5, 0x1.dcp-59},
    {0x1.000001ad7f29bp+0, 0x0p+0, -0x1.efd30c8e518b9p-25, -0x1.64p-81},
};
/* the references: F_lgamma */
static const double F_lgamma[][4] = {
    {0x1p-1, 0x0p+0, 0x1.250d048e7a1bdp-1, 0x1.7cp-58},
    {0x1.8p+0, 0x0p+0, -0x1.eeb95b094c191p-4, -0x1.348p-58},
    {0x1p+1, 0x0p+0, 0x0p+0, 0x0p+0},
    {0x1.8p+1, 0x0p+0, 0x1.62e42fefa39efp-1, 0x1.acp-56},
    {0x1.99999ap-4, 0x0p+0, 0x1.2058e33de2cb1p+1, -0x1.bdp-53},
    {-0x1p-1, 0x0p+0, 0x1.43f89a3f0edd6p+0, 0x1.06p-55},
    {0x1.4p+3, 0x0p+0, 0x1.99a8921a7f7cfp+3, 0x1.2c8p-51},
    {0x1.9p+6, 0x0p+0, 0x1.67225b4879462p+8, 0x1.68p-50},
    {0x1.762d86p+0, 0x0p+0, -0x1.f19b9bcc38a3cp-4, -0x1.748p-58},
    {-0x1.4p+1, 0x0p+0, -0x1.ccbf9f5ed0f16p-5, 0x1.dcp-59},
    {0x1.000002p+0, 0x0p+0, -0x1.2788cc7cc6988p-24, 0x1.9fp-78},
};
/* the references: D_tgamma */
static const double D_tgamma[][4] = {
    {0x1p-1, 0x0p+0, 0x1.c5bf891b4ef6bp+0, -0x1.618p-54},
    {0x1.8p+0, 0x0p+0, 0x1.c5bf891b4ef6bp-1, -0x1.618p-55},
    {0x1.4p+2, 0x0p+0, 0x1.8p+4, 0x0p+0},
    {0x1.4p+3, 0x0p+0, 0x1.626p+18, 0x0p+0},
    {0x1.55p+7, 0x0p+0, 0x1.9589f849167a8p+1015, -0x1.6p+961},
    {0x1.999999999999ap-4, 0x0p+0, 0x1.306ea7b280d87p+3, 0x1.95p-51},
    {-0x1p-1, 0x0p+0, -0x1.c5bf891b4ef6bp+1, 0x1.618p-53},
    {-0x1.8p+0, 0x0p+0, 0x1.2e7fb0bcdf4f2p+1, -0x1.d8p-54},
    {0x1.7p+4, 0x0p+0, 0x1.e77526159f06cp+69, 0x0p+0},
};
/* the references: F_tgamma */
static const double F_tgamma[][4] = {
    {0x1p-1, 0x0p+0, 0x1.c5bf891b4ef6bp+0, -0x1.618p-54},
    {0x1.8p+0, 0x0p+0, 0x1.c5bf891b4ef6bp-1, -0x1.618p-55},
    {0x1.4p+2, 0x0p+0, 0x1.8p+4, 0x0p+0},
    {0x1.4p+3, 0x0p+0, 0x1.626p+18, 0x0p+0},
    {0x1.99999ap-4, 0x0p+0, 0x1.306ea7632b8d6p+3, 0x1.7cp-52},
    {-0x1p-1, 0x0p+0, -0x1.c5bf891b4ef6bp+1, 0x1.618p-53},
    {-0x1.8p+0, 0x0p+0, 0x1.2e7fb0bcdf4f2p+1, -0x1.d8p-54},
    {0x1.7p+4, 0x0p+0, 0x1.e77526159f06cp+69, 0x0p+0},
};
int main(void) {
    VERIFY1(erf, D_erf, 53, 1.0);
    VERIFY1(erff, F_erf, 24, 1.0);
    VERIFY1(erfc, D_erfc, 53, 1.0);
    VERIFY1(erfcf, F_erfc, 24, 1.0);
    VERIFY1(lgamma, D_lgamma, 53, 1.0);
    VERIFY1(lgammaf, F_lgamma, 24, 1.0);
    VERIFY1(tgamma, D_tgamma, 53, 1.0);
    VERIFY1(tgammaf, F_tgamma, 24, 1.0);
    printf("test 10 erf, erfc, lgamma, tgamma, bounded, in double and float forms: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
