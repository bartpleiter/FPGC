/* special values (zeros, infinities, NaNs, the largest finite, subnormals, overflow and
   underflow) of the functions of C99 7.12, where Annex F (F.9, IEC 60559) or the math itself fixes the
   result. A zero's sign is read as 1/x (so +0 is +inf, -0 is -inf). A NaN is tested as x != x. The
   exact results (1, 2, 24, 0.75 ...) are representable, so the checks are ==. Functions not in Annex F
   (cbrt) use the mathematical value. errno and the exception flags are not checked.
   Printed: FAIL lines. Exit status 1 if there is any. */
#include <math.h>
#include <stdio.h>

static int bad;
#define CHECK(name, got, want) do { if ((double)(got) != (double)(want)) { \
    printf("FAIL %s: got %.17g, want %.17g\n", name, (double)(got), (double)(want)); bad++; } } while (0)
#define CHECKNAN(name, got) do { double g_ = (double)(got); if (g_ == g_) { \
    printf("FAIL %s: got %.17g, want NaN\n", name, g_); bad++; } } while (0)

int main(void) {
    double inf = 1.0 / 0.0, nan0 = nan(""), mx = 1.7976931348623157e308, mn = 4.9406564584124654e-324;
    double nz = -0.0, pz = 0.0, one_ = 1.0;
    int e;
    double ip;
    /* sqrt, fabs, floor, ceil, fmod, modf, frexp, ldexp (existing, and sqrt is C99's correctly rounded) */
    CHECK("1/sqrt(-0)", 1 / sqrt(nz), -inf);
    CHECKNAN("sqrt(-1)", sqrt(-1.0));
    CHECK("sqrt(inf)", sqrt(inf), inf);
    CHECKNAN("sqrt(-inf)", sqrt(-inf));
    CHECK("sqrt(2)", sqrt(2.0), 1.4142135623730951);
    CHECK("sqrt(2.25)", sqrt(2.25), 1.5);
    CHECK("1/fabs(-0)", 1 / fabs(nz), inf);
    CHECK("fabs(-inf)", fabs(-inf), inf);
    CHECK("1/floor(-0)", 1 / floor(nz), -inf);
    CHECK("floor(-0.5)", floor(-0.5), -1.0);
    CHECK("1/ceil(-0.5)", 1 / ceil(-0.5), -inf);
    CHECK("ceil(inf)", ceil(inf), inf);
    CHECKNAN("fmod(1,0)", fmod(1.0, pz));
    CHECKNAN("fmod(inf,1)", fmod(inf, 1.0));
    CHECK("fmod(1,inf)", fmod(1.0, inf), 1.0);
    CHECK("1/fmod(-0,1)", 1 / fmod(nz, 1.0), -inf);
    CHECK("1/sin(-0)", 1 / sin(nz), -inf);
    CHECK("tanh(inf)", tanh(inf), 1.0);
    CHECK("tanh(-inf)", tanh(-inf), -1.0);
    CHECK("1/atan(-0)", 1 / atan(nz), -inf);
    CHECK("frexp(1024,&e) mantissa", frexp(1024.0, &e), 0.5);
    CHECK("frexp(1024,&e) exponent", e, 11);
    CHECK("frexp(0,&e)", frexp(0.0, &e), 0.0);
    CHECK("ldexp(0.5,11)", ldexp(0.5, 11), 1024.0);
    CHECK("ldexp(mx,-1)", ldexp(mx, -1), mx / 2);
    CHECK("modf(-2.5,&ip)", modf(-2.5, &ip), -0.5);
    /* exp, exp2, expm1, log, log1p, log2 */
    CHECK("exp2(inf)", exp2(inf), inf);
    CHECK("exp2(-inf)", exp2(-inf), 0.0);
    CHECK("exp2(1024)", exp2(1024.0), inf);
    CHECK("exp2(-1075)", exp2(-1075.0), 0.0);
    CHECK("exp2(-1074)", exp2(-1074.0), mn);
    CHECK("exp2(-0)", exp2(nz), 1.0);
    CHECKNAN("exp2(nan)", exp2(nan0));
    CHECK("1/expm1(-0)", 1 / expm1(nz), -inf);
    CHECK("1/expm1(+0)", 1 / expm1(pz), inf);
    CHECK("expm1(inf)", expm1(inf), inf);
    CHECK("expm1(-inf)", expm1(-inf), -1.0);
    CHECK("expm1(-1e-300)", expm1(-1e-300), -1e-300);            /* tiny: the argument itself */
    CHECK("expm1(mx)", expm1(mx), inf);                           /* overflow */
    CHECK("log1p(-1)", log1p(-1.0), -inf);
    CHECKNAN("log1p(-2)", log1p(-2.0));
    CHECK("1/log1p(-0)", 1 / log1p(nz), -inf);
    CHECK("log1p(inf)", log1p(inf), inf);
    CHECK("log1p(1e-300)", log1p(1e-300), 1e-300);
    CHECK("log2(0)", log2(pz), -inf);
    CHECK("log2(-0)", log2(nz), -inf);
    CHECK("log2(1)", log2(one_), 0.0);
    CHECK("log2(0.5)", log2(0.5), -1.0);
    CHECK("log2(2^-1074)", log2(mn), -1074.0);
    CHECKNAN("log2(-1)", log2(-1.0));
    CHECK("log2(inf)", log2(inf), inf);
    CHECK("log2(max)", log2(mx) > 1023.9, 1);
    /* acosh, asinh, atanh */
    CHECK("acosh(1)", acosh(1.0), 0.0);
    CHECKNAN("acosh(0.5)", acosh(0.5));
    CHECK("acosh(inf)", acosh(inf), inf);
    CHECK("1/asinh(-0)", 1 / asinh(nz), -inf);
    CHECK("asinh(-inf)", asinh(-inf), -inf);
    CHECK("asinh(2^-1074)", asinh(mn), mn);
    CHECK("1/atanh(+0)", 1 / atanh(pz), inf);
    CHECK("atanh(1)", atanh(1.0), inf);
    CHECK("atanh(-1)", atanh(-1.0), -inf);
    CHECKNAN("atanh(2)", atanh(2.0));
    /* erf, erfc, lgamma, tgamma */
    CHECK("1/erf(-0)", 1 / erf(nz), -inf);
    CHECK("erf(inf)", erf(inf), 1.0);
    CHECK("erf(-inf)", erf(-inf), -1.0);
    CHECK("erfc(-0)", erfc(nz), 1.0);
    CHECK("erfc(inf)", erfc(inf), 0.0);
    CHECK("erfc(-inf)", erfc(-inf), 2.0);
    CHECK("erfc(30)", erfc(30.0), 0.0);                           /* underflow */
    CHECK("lgamma(1)", lgamma(1.0), 0.0);
    CHECK("lgamma(2)", lgamma(2.0), 0.0);
    CHECK("lgamma(0)", lgamma(pz), inf);
    CHECK("lgamma(-0)", lgamma(nz), inf);
    CHECK("lgamma(-1)", lgamma(-1.0), inf);                       /* a pole: +inf (F.9.7.4) */
    CHECK("lgamma(-inf)", lgamma(-inf), inf);
    CHECK("tgamma(1)", tgamma(1.0), 1.0);
    CHECK("tgamma(5)", tgamma(5.0), 24.0);
    CHECK("tgamma(+0)", tgamma(pz), inf);
    CHECK("tgamma(-0)", tgamma(nz), -inf);
    CHECKNAN("tgamma(-1)", tgamma(-1.0));
    CHECK("tgamma(inf)", tgamma(inf), inf);
    CHECKNAN("tgamma(-inf)", tgamma(-inf));
    CHECK("tgamma(172)", tgamma(172.0), inf);                     /* overflow */
    /* hypot, cbrt, pow */
    CHECK("hypot(inf,nan)", hypot(inf, nan0), inf);               /* F.9.8.4 */
    CHECK("hypot(-inf,0)", hypot(-inf, 0.0), inf);
    CHECK("hypot(3,4)", hypot(3.0, 4.0), 5.0);
    CHECK("hypot(0,0)", hypot(0.0, 0.0), 0.0);
    CHECK("hypot(max,max)", hypot(mx, mx), inf);
    CHECK("cbrt(-27)", cbrt(-27.0), -3.0);
    CHECK("1/cbrt(-0)", 1 / cbrt(nz), -inf);
    CHECK("cbrt(-inf)", cbrt(-inf), -inf);
    CHECK("cbrt(mn)", cbrt(mn) > 0, 1);
    CHECK("pow(nan,0)", pow(nan0, 0.0), 1.0);                     /* F.9.4.4 */
    CHECK("pow(1,nan)", pow(1.0, nan0), 1.0);
    CHECK("pow(-1,inf)", pow(-1.0, inf), 1.0);
    CHECK("pow(0,-1)", pow(pz, -1.0), inf);
    CHECK("pow(-0,-3)", pow(nz, -3.0), -inf);
    CHECK("pow(-0,-2)", pow(nz, -2.0), inf);
    CHECK("pow(-2,3)", pow(-2.0, 3.0), -8.0);
    CHECK("exp(-inf)", exp(-inf), 0.0);
    CHECK("log(0)", log(pz), -inf);
    /* the float forms of the same results */
    CHECK("exp2f(-inf)", exp2f(-inf), 0.0f);
    CHECK("exp2f(128)", exp2f(128.0f), inf);
    CHECK("log2f(0)", log2f(0.0f), -inf);
    CHECK("expm1f(-inf)", expm1f(-inf), -1.0f);
    CHECK("log1pf(-1)", log1pf(-1.0f), -inf);
    CHECK("cbrtf(-8)", cbrtf(-8.0f), -2.0f);
    CHECK("hypotf(inf,nan)", hypotf(inf, nan0), inf);
    CHECK("tgammaf(-0)", tgammaf(nz), -inf);
    CHECK("erff(inf)", erff(inf), 1.0f);
    CHECK("lgammaf(0)", lgammaf(0.0f), inf);
    CHECK("acoshf(1)", acoshf(1.0f), 0.0f);
    CHECK("atanhf(-1)", atanhf(-1.0f), -inf);
    printf("test 06 special values: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
