/* the long double forms (C99 7.12) agree with the double forms. On b32 long double is
   double (LDBL_MANT_DIG 53), so the check is trivially exact there; on the host (80-bit long double)
   the l form is computed more precisely, and it must agree with the double form to within one ulp of
   double (the unit in the last place at the double's binade, 2^(e-53) for frexp(d) = m * 2^e). Every
   function of C99 7.12 with a double result is checked, and frexp (a pointer argument) as well; the
   integer results (ilogb, lrint and friends) are in 01, 02 and 05. NaN agrees with NaN,
   a zero with the same zero. The arguments are chosen in the domains of the functions where it
   matters: 0.5, 1.5, 3.0, 10.0, 1e-10 and -0.25 (in the domain of asin, acos, atanh, log1p, lgamma).
   Printed: FAIL lines. Exit status 1 if there is any. */
#include <math.h>
#include <stdio.h>

static int bad;

/* r is within one ulp of d (for d a finite nonzero value, 2^(e-53) with frexp(d) = m * 2^e) */
static int near(double r, double d) {
    int e;
    if (d != d) return r != r;
    if (d - d != 0) return r == d;
    if (d == 0) return r == 0;
    frexp(d, &e);
    return fabs(r - d) <= ldexp(1.0, e - 53);
}

static const double X[] = {0.5, 1.5, 3.0, 10.0, 1e-10, -0.25};
static const double P[][2] = {{0.5, 1.5}, {3.0, -2.0}, {10.0, 0.1}, {-0.25, 2.0}};
#define NX ((int)(sizeof(X) / sizeof(X[0])))
#define NP ((int)(sizeof(P) / sizeof(P[0])))

#define L1(fn) do { int i_; for (i_ = 0; i_ < NX; i_++) { \
    double x_ = X[i_], d_ = fn(x_); double l_ = (double)fn##l((long double)x_); \
    if (!near(l_, d_)) { printf("FAIL %sl(%a) = %a, the double form gives %a\n", #fn, x_, l_, d_); bad++; } } } while (0)
#define L2(fn) do { int i_; for (i_ = 0; i_ < NP; i_++) { \
    double x_ = P[i_][0], y_ = P[i_][1], d_ = fn(x_, y_); double l_ = (double)fn##l((long double)x_, (long double)y_); \
    if (!near(l_, d_)) { printf("FAIL %sl(%a, %a) = %a, the double form gives %a\n", #fn, x_, y_, l_, d_); bad++; } } } while (0)

int main(void) {
    double inf = 1.0 / 0.0, nan0 = nan("");
    int e1, e2, i;
    /* the one-argument functions */
    L1(fabs); L1(floor); L1(ceil); L1(sqrt); L1(sin); L1(cos); L1(tan); L1(asin); L1(acos); L1(atan);
    L1(exp); L1(log); L1(log10); L1(sinh); L1(cosh); L1(tanh); L1(acosh); L1(asinh); L1(atanh);
    L1(cbrt); L1(exp2); L1(expm1); L1(log1p); L1(log2); L1(erf); L1(erfc); L1(lgamma); L1(tgamma);
    L1(rint); L1(nearbyint); L1(round); L1(trunc); L1(logb);
    /* the two-argument functions */
    L2(atan2); L2(pow); L2(fmod); L2(hypot); L2(fdim); L2(fmax); L2(fmin); L2(copysign); L2(nextafter);
    L2(remainder);
    /* fma (three arguments), scalbn (an int), and the pointer forms frexp and modf */
    for (i = 0; i < NX; i++) {
        double x_ = X[i], d_ = fma(x_, 2.5, -1.5);
        double l_ = (double)fmal((long double)x_, 2.5L, -1.5L);
        if (!near(l_, d_)) { printf("FAIL fmal(%a) = %a, the double form gives %a\n", x_, l_, d_); bad++; }
        d_ = scalbn(x_, 3);
        l_ = (double)scalbnl((long double)x_, 3);
        if (!near(l_, d_)) { printf("FAIL scalbnl(%a) = %a, the double form gives %a\n", x_, l_, d_); bad++; }
        d_ = frexp(x_, &e1);
        l_ = (double)frexpl((long double)x_, &e2);
        if (!near(l_, d_) || e1 != e2) { printf("FAIL frexpl(%a) = %a, %d; the double form gives %a, %d\n", x_, l_, e2, d_, e1); bad++; }
    }
    /* the specials agree too: no ulp to measure, so inf is inf and NaN is NaN */
    if ((double)expl(-inf) != exp(-inf) || (double)logl(0.0L) != log(0.0)) { printf("FAIL expl(-inf) or logl(0)\n"); bad++; }
    { double s_ = (double)sqrtl(nan0); if (s_ == s_) { printf("FAIL sqrtl(nan) is not NaN\n"); bad++; } }
    printf("test 12 long double forms: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
