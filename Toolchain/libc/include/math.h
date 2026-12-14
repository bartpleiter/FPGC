/* math.h: the mathematics (C99 7.12). The functions are in libc/math.c. */

#ifndef B32C_MATH_H
#define B32C_MATH_H

double fabs(double);
double floor(double);
double ceil(double);
double sqrt(double);
double sin(double);
double cos(double);
double tan(double);
double asin(double);
double acos(double);
double atan(double);
double atan2(double, double);
double exp(double);
double log(double);
double log10(double);
double pow(double, double);
double fmod(double, double);
double frexp(double, int *);
double ldexp(double, int);
double modf(double, double *);
double sinh(double);
double cosh(double);
double tanh(double);

/* the inverse hyperbolic functions (C99 7.12.4), in their three forms. */
double atanh(double); float atanhf(float); double atanhl(double);
double asinh(double); float asinhf(float); double asinhl(double);
double acosh(double); float acoshf(float); double acoshl(double);
/* exp2, expm1, log1p, log2 (C99 7.12.7, 7.12.1), in their three forms. */
double exp2(double); float exp2f(float); double exp2l(double);
double expm1(double); float expm1f(float); double expm1l(double);
double log1p(double); float log1pf(float); double log1pl(double);
double log2(double); float log2f(float); double log2l(double);
/* C99 7.12p9: the functions report errors through errno */
#define MATH_ERRNO 1
#define MATH_ERREXCEPT 2
#define math_errhandling MATH_ERRNO

/* The largest finite value. b32cc folds floating constant expressions
   itself (b32cc/expr.c eval_const_fp), so 1.0/0.0 is a constant +inf here,
   usable in a static initializer; at run time the division gives inf too.
   HUGE_VAL was a call to __b32_huge_val() before, which no initializer takes. */
#define HUGE_VAL (1.0/0.0)
#define INFINITY (1.0f/0.0f)
#define HUGE_VALF (1.0f/0.0f)
#define NAN (0.0/0.0)

/* C99 7.12.3 the FP classification macros (their values). */
#define FP_NAN 0
#define FP_INFINITE 1
#define FP_NORMAL 2
#define FP_SUBNORMAL 3
#define FP_ZERO 4

/* C99 7.12.11.2; a plain function is enough (b32cc has no _Generic) */
int isnan(double);

/* the rounding functions (C99 7.12.9), in their three forms. long double
 * is double on b32, and the f forms compute in double. */
double rint(double); float rintf(float); double rintl(double);
double nearbyint(double); float nearbyintf(float); double nearbyintl(double);
long lrint(double); long lrintf(float); long lrintl(double);
long long llrint(double); long long llrintf(float); long long llrintl(double);
double round(double); float roundf(float); double roundl(double);
long lround(double); long lroundf(float); long lroundl(double);
long long llround(double); long long llroundf(float); long long llroundl(double);
double trunc(double); float truncf(float); double truncl(double);
double copysign(double, double); float copysignf(float, float); double copysignl(double, double);
double remainder(double, double); float remainderf(float, float); double remainderl(double, double);
double remquo(double, double, int*); float remquof(float, float, int*); double remquol(double, double, int*);
double nan(const char*); float nanf(const char*); double nanl(const char*);
double nextafter(double, double); float nextafterf(float, float); double nextafterl(double, double);
double nexttoward(double, long double); float nexttowardf(float, long double); double nexttowardl(double, long double);

/* fdim, fmax, fmin (C99 7.12.12), fma (7.12.13.4) */
double fdim(double, double); float fdimf(float, float); double fdiml(double, double);
double fmax(double, double); float fmaxf(float, float); double fmaxl(double, double);
double fmin(double, double); float fminf(float, float); double fminl(double, double);
double fma(double, double, double); float fmaf(float, float, float); double fmal(double, double, double);

/* ilogb, logb, scalbn, scalbln (C99 7.12.6.5, .6, .12, .13) */
#define FP_ILOGB0 (-2147483647 - 1)
#define FP_ILOGBNAN (-2147483647 - 1) /* glibc: ilogb(nan) is INT_MIN */
#define FP_ILOGBMAX 2147483647
int ilogb(double); int ilogbf(float); int ilogbl(double);
double logb(double); float logbf(float); double logbl(double);
double scalbn(double, int); float scalbnf(float, int); double scalbnl(double, int);
double scalbln(double, long); float scalblnf(float, long); double scalblnl(double, long);

/* classification (C99 7.12.11), the comparison macros (F.9)
 * and the rest of the macro set. long double is double on b32. */
#define HUGE_VALL (1.0/0.0)
typedef float float_t;
typedef double double_t;
int fpclassify(double); int isinf(double); int isfinite(double);
int isnormal(double); int signbit(double);
int _fpclassifyf(float); int _isnormalf(float);
/* C99 7.12.3: the classification names are macros taking any real floating
 * type (long double is double here); they call the functions above.
 * fpclassify and isnormal pick a float form by the argument's size, because a
 * promoted float subnormal looks normal in double. */
#define isnan(x) isnan((double)(x))
#define fpclassify(x) (sizeof(x) == 4 ? _fpclassifyf(x) : fpclassify((double)(x)))
#define isinf(x) isinf((double)(x))
#define isfinite(x) isfinite((double)(x))
#define isnormal(x) (sizeof(x) == 4 ? _isnormalf(x) : isnormal((double)(x)))
#define signbit(x) signbit((double)(x))
#define isgreater(x, y) ((x) > (y))
#define isgreaterequal(x, y) ((x) >= (y))
#define isless(x, y) ((x) < (y))
#define islessequal(x, y) ((x) <= (y))
#define islessgreater(x, y) ((x) < (y) || (x) > (y))
/* isunordered is true only when x or y is a NaN (C99 7.12.14p2), not for equal values */
#define isunordered(x, y) (isnan(x) || isnan(y))
float modff(float, float*); long double modfl(long double, long double*);
float frexpf(float, int*); double frexpl(double, int*);
float ldexpf(float, int); double ldexpl(double, int);

/* float and long double forms of the existing functions (C99 7.12); long double is double on b32. */
float fabsf(float); double fabsl(double);
float floorf(float); double floorl(double);
float ceilf(float); double ceill(double);
float sqrtf(float); double sqrtl(double);
float sinf(float); double sinl(double);
float cosf(float); double cosl(double);
float tanf(float); double tanl(double);
float asinf(float); double asinl(double);
float acosf(float); double acosl(double);
float atanf(float); double atanl(double);
float atan2f(float, float); double atan2l(double, double);
float expf(float); double expl(double);
float logf(float); double logl(double);
float log10f(float); double log10l(double);
float sinhf(float); double sinhl(double);
float coshf(float); double coshl(double);
float tanhf(float); double tanhl(double);
float fmodf(float, float); double fmodl(double, double);
float powf(float, float); double powl(double, double);
double cbrt(double); float cbrtf(float); double cbrtl(double);
double hypot(double, double); float hypotf(float, float); double hypotl(double, double);
/* erf/erfc/lgamma/tgamma (C99 7.12.5), in their three forms. */
double erf(double); float erff(float); double erfl(double);
double erfc(double); float erfcf(float); double erfcl(double);
double lgamma(double); float lgammaf(float); double lgammal(double);
double tgamma(double); float tgammaf(float); double tgammal(double);

#endif