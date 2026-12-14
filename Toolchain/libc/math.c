/* math: fabs, sin, tan, atan -- the four Doom calls (math.h). All in C on
 * libc/rt's soft float (C99 7.12), double in and out, C99 Annex F special cases:
 * sin(+-0) = +-0, sin(+-inf) and tan(+-inf) are NaN, atan(+-inf) = +-pi/2,
 * atan(+-0) = +-0, and a NaN argument gives that NaN back. (FPGC's soft float
 * has no way to raise the FE_INVALID exception glibc would, so only the value
 * matches, not the flag.)
 *
 * sin and tan reduce mod pi/2 with a four-part Cody-Waite table: pi/2 split
 * into four doubles of 26 significant bits each, so n * part is exact for the
 * n a double argument gives (n < 2^27, i.e. |x| below about 2e8; beyond that
 * the reduction degrades, as any double-precision reduction must). n comes
 * from rounding x * 2/pi, and a fixup keeps r = x - n*pi/2 within +-pi/4.
 * sin and cos then run Taylor series on r^2 <= pi^2/16, which rounds to a few
 * ulp; tan is that sin over that cos.
 *
 * atan (C99 7.12.4) uses the halving identity atan(y) - atan(u) =
 * atan((y - u) / (1 + y*u)) with u the nearest power of two below y (the
 * subtraction is then exact by Sterbenz), seven table constants atan(2^-k),
 * then a Taylor series on the tiny remainder; |x| > 1 goes through
 * atan(x) = +-pi/2 - atan(1/x). glibc's atan is correctly rounded, and so are
 * the table constants here, so results agree with it to a few ulp. */
#include <math.h>
/* the classification macros of 7.12.3 would expand inside the definitions below */
#undef isnan
#undef fpclassify
#undef isinf
#undef isfinite
#undef isnormal
#undef signbit
#include <errno.h> /* the domain and pole errors go to errno */

typedef unsigned long long u64;

union dbits {
  double d;
  u64 u;
};

static u64 dbits(double d) {
  union dbits x;
  x.d = d;
  return x.u;
}

static double udbl(u64 u) {
  union dbits x;
  x.u = u;
  return x.d;
}

/* fabs goes through the bits, not a comparison: -0.0 < 0.0 is false, so the
 * comparison form returns -0.0, and 1/fabs(-0.0) would be -inf (C99 F.9.3.3) */
double fabs(double x) { return udbl(dbits(x) & 0x7fffffffffffffffULL); }

/* pi/2 split for the reduction: c1 has its low 27 bits clear, and each part
 * after it carries 26 significant bits, so n * part is exact. */
static const double PIO2_C1 = 1.5707963109016418;      /* pi/2 with 26 bits */
static const double PIO2_C2 = 1.5893254712295857e-08;
static const double PIO2_C3 = 6.123233932053594e-17;
static const double PIO2_C4 = 6.368317055225283e-25;
static const double PIO2     = 1.5707963267948966;     /* pi/2, nearest double */
static const double TWO_OVER_PI = 0.6366197723675814;  /* 2/pi, nearest double */

/* sin and cos of the reduced r (|r| <= pi/4): the Taylor series of C99
 * 7.12.4.1 and 7.12.4.2 in z = r*r, to r^17 and r^18. */
static double sin_taylor(double r)
{
    double z = r * r;
    double v = 2.8114572543455206e-15;  /* 1/17! */
    v = v * z - 7.647163731819816e-13;  /* -1/15! */
    v = v * z + 1.6059043836821613e-10; /* 1/13! */
    v = v * z - 2.505210838544172e-08;  /* -1/11! */
    v = v * z + 2.7557319223985893e-06; /* 1/9! */
    v = v * z - 1.984126984126984e-04;  /* -1/7! */
    v = v * z + 8.333333333333333e-03;  /* 1/5! */
    v = v * z - 0.16666666666666666;    /* -1/3! */
    return r * (v * z + 1.0);
}
static double cos_taylor(double r)
{
    double z = r * r;
    double v = 4.110317623312165e-19;   /* 1/20! */
    v = v * z - 1.5619206968586225e-16; /* -1/18! */
    v = v * z + 4.779477332387385e-14;  /* 1/16! */
    v = v * z - 1.1470745597729724e-11; /* -1/14! */
    v = v * z + 2.08767569878681e-09;   /* 1/12! */
    v = v * z - 2.7557319223985888e-07; /* -1/10! */
    v = v * z + 2.4801587301587302e-05; /* 1/8! */
    v = v * z - 1.3888888888888889e-03; /* -1/6! */
    v = v * z + 4.1666666666666664e-02; /* 1/4! */
    v = v * z - 0.5;                    /* -1/2! */
    return v * z + 1.0;
}

/* The binary digits of 2/pi, 32 to a word after the point (w[0] holds bits 1..32).
 * Enough for every double: an argument below 2^1024 spends at most the first 31
 * words on its integer part, and the words past that give the fraction. */
static const unsigned long TWO_OVER_PI_W[36] = {
    0xa2f9836eUL, 0x4e441529UL, 0xfc2757d1UL, 0xf534ddc0UL,
    0xdb629599UL, 0x3c439041UL, 0xfe5163abUL, 0xdebbc561UL,
    0xb7246e3aUL, 0x424dd2e0UL, 0x06492eeaUL, 0x09d1921cUL,
    0xfe1deb1cUL, 0xb129a73eUL, 0xe88235f5UL, 0x2ebb4484UL,
    0xe99c7026UL, 0xb45f7e41UL, 0x3991d639UL, 0x835339f4UL,
    0x9c845f8bUL, 0xbdf9283bUL, 0x1ff897ffUL, 0xde05980fUL,
    0xef2f118bUL, 0x5a0a6d1fUL, 0x6d367ecfUL, 0x27cb09b7UL,
    0x4f463f66UL, 0x9e5fea2dUL, 0x7527bac7UL, 0xebe5f17bUL,
    0x3d0739f7UL, 0x8a5292eaUL, 0x6bfb5fb1UL, 0x1f8d5d08UL,
};

/* Payne-Hanek reduction for the large arguments, where the Cody-Waite table below
 * has run out. x = m * 2^(d-1) with m a 53-bit integer and d the biased exponent
 * less 1074, so x * 2/pi = m * frac(2/pi) * 2^(d-1153): the product of m with the
 * 36 words of TWO_OVER_PI_W (frac(2/pi) to 1152 bits, most significant word first)
 * is accumulated exactly into 38 32-bit limbs p[] (limb i weighs 2^32i). The bits
 * of x * 2/pi around its binary point sit at position K = 1153 - d (117..1114 for
 * every x this path sees), so a 128-bit window of p starting at bit K-64 gives:
 * w[0], w[1] the top 64 fraction bits, w[1]'s top bit the round bit, w[2]'s low
 * two bits the quadrant. The fraction times pi/2 is then good to about 1e-19. */
static double reduce_pio2_big(double x, int *q)
{
    union dbits xb;
    u64 m, t;
    unsigned long p[38], w[4];
    int i, j, d, s, rnd;
    double r;
    xb.d = fabs(x);
    m = (xb.u & 0x000fffffffffffffULL) | 0x0010000000000000ULL;
    d = (int)(xb.u >> 52) - 1074;
    for (i = 0; i < 38; i++)
        p[i] = 0;
    for (j = 0; j < 2; j++) { /* m goes in as two 32-bit halves; half j's
                                 product lands one limb higher, so word 35-i+j */
        unsigned long part = j ? m >> 32 : m & 0xffffffffUL;
        u64 carry = 0;
        for (i = j; i < 38; i++) { /* the product spans 38 limbs */
            int k = 35 - i + j;
            t = (u64)part * (k >= 0 && k < 36 ? TWO_OVER_PI_W[k] : 0)
                + p[i] + carry;
            /* the cast matters: unsigned long * unsigned long would wrap */
            p[i] = (unsigned long)t;
            carry = t >> 32;
        }
    }
    s = 1089 - d; /* first bit of the 128-bit window: limb s>>5, bit s&31 */
    for (i = 0; i < 4; i++) {
        unsigned long v = s / 32 + i < 38 ? p[s / 32 + i] : 0;
        unsigned long n = s / 32 + i + 1 < 38 ? p[s / 32 + i + 1] : 0;
        w[i] = s % 32 ? (v >> (s % 32)) | (n << (32 - (s % 32))) : v;
    }
    rnd = (int)((w[1] >> 31) & 1); /* fraction at least a half: n rounds up */
    *q = ((int)(w[2] & 3) + rnd) & 3;
    r = ((double)w[1] * 2.3283064365386963e-10
         + (double)w[0] * 5.421010862427522e-20 - rnd) * 1.5707963267948966;
    if (x < 0.0) { /* the quadrant counts down as x goes negative */
        *q = (4 - *q) & 3;
        r = -r;
    }
    return r;
}

/* x reduced mod pi/2: returns the quadrant in *q, r = x - n*pi/2, |r| <= pi/4 */
static double reduce_pio2(double x, int *q)
{
    double qd, t, n, r;
    long ln;
    if (fabs(x) >= 67108864.0) /* 2^26: n would pass the exact Cody-Waite range */
        return reduce_pio2_big(x, q);
    qd = x * TWO_OVER_PI;
    t = qd < 0 ? qd - 0.5 : qd + 0.5;
    ln = (long)t;               /* a temp, not (double)(long)t at once:
                                   b32cc's legalize chokes on that pair */
    /* (long) truncates toward zero, and qd-0.5 has already moved a negative
       qd away from zero, so trunc(t) is the round; no flip for signs */
    n = (double)ln;
    r = ((x - n * PIO2_C1) - n * PIO2_C2) - n * PIO2_C3;
    r = r - n * PIO2_C4;
    *q = (int)(n) & 3;
    if (r > 0.7853981633974483) { r -= PIO2; *q = (*q + 1) & 3; } /* fixups keep
        |r| <= pi/4 when x * 2/pi landed the wrong side of pi/4 (within its own
        rounding); only the boundary band of x ever takes them. Moving r down
        pi/2 means n went up one, so the quadrant does too */
    else if (r < -0.7853981633974483) { r += PIO2; *q = (*q + 3) & 3; }
    return r;
}

double sin(double x)
{
    int q;
    double r;
    if (x != x) return x;           /* C99 F.10.3: sin(NaN) is that NaN */
    if (x == 0.0) return x;         /* sin(+-0) is +-0; x == x + x below also catches zeros */
    if (x == x + x) return x - x;   /* sin(+-inf) is NaN (no FE flag to raise) */
    r = reduce_pio2(x, &q);
    switch (q) {
    case 0: return sin_taylor(r);
    case 1: return cos_taylor(r);
    case 2: return -sin_taylor(r);
    default: return -cos_taylor(r);
    }
}

double tan(double x)
{
    int q;
    double r;
    if (x == 0.0) return x;         /* tan(+-0) is +-0 */
    if (x != x) return x;
    if (x == x + x) return x - x;   /* tan(+-inf) is NaN */
    r = reduce_pio2(x, &q);
    /* tan has period pi: even quadrants give tan(r), odd give -1/tan(r) */
    return (q & 1)
        ? -(cos_taylor(r) / sin_taylor(r))
        : (sin_taylor(r) / cos_taylor(r));
}

static double atan_pos(double u, double du); /* defined with atan2 below */

double atan(double x)
{
    if (x != x) return x;                     /* atan(NaN) is that NaN */
    if (x == 0.0) return x;                   /* atan(+-0) = +-0 */
    if (x == x + x) return x < 0 ? -PIO2 : PIO2; /* atan(+-inf) = +-pi/2 */
    return x < 0.0 ? -atan_pos(-x, 0.0) : atan_pos(x, 0.0);
}
/* floor (C99 7.12.1): for |x| < 2^53 truncate to long long and step down when
 * the truncated value is above x; beyond that every double is already an
 * integer (and +-inf and NaN return as they are). the torture test
 * 990826-0 calls it. */
double floor(double x) {
    if (x != x) /* NaN */
        return x;
    if (x >= 9007199254740992.0 || x < -9007199254740992.0)
        return x;
    long long t = (long long)x; /* truncates toward zero */
    double f = (double)t;
    if (f > x)
        f -= 1.0;
    /* floor(-0.0) is -0.0: truncation gives +0, so the sign comes from 1 / -0.0 = -inf */
    if (f == 0.0 && 1.0 / x < 0.0)
        f = -0.0;
    return f;
}

/* The rest of 7.12: ceil, sqrt, exp, log, log10, pow, fmod, frexp, ldexp,
 * cos, atan2, asin, acos, HUGE_VAL. The exact ones work on IEEE bits through a union;
 * the transcendentals are series with a stopping test, not tables of coefficients. */

/* u64, the bit union and the fabs that uses it are at the top, next to the
 * trigonometric reduction that shares them */

#define D_INF 0x7ff0000000000000ULL
#define D_ABSMASK 0x7fffffffffffffffULL
#define D_NAN 0x7ff8000000000000ULL
#define PI 3.14159265358979323846
#define HALF_PI 1.57079632679489661923
#define LN2 0.69314718055994530942

static int isinf_(double x) {
  return (dbits(x) & D_ABSMASK) == D_INF;
}

static int finite_(double x) {
  return (dbits(x) & D_ABSMASK) < D_INF;
}

static double nan_(void) {
  return udbl(D_NAN);
}

/* the sign of a non-zero value, as +-1.0 */
static double sgn(double v) {
  return 1.0 / v < 0.0 ? -1.0 : 1.0;
}

double __b32_huge_val(void) {
  return udbl(D_INF);
}

/* C99 7.12.11.2 isnan; a value equals itself unless it is a NaN */
int isnan(double x) {
  return x != x;
}

double ceil(double x) {
  long long t;
  double f;
  if (!finite_(x))
    return x; /* +-inf and NaN: ceil of them is themselves */
  if (x >= 4503599627370496.0 || x <= -4503599627370496.0)
    return x; /* 2^52: x is already an integer, and the long long below would wrap */
  t = (long long)x; /* truncates toward zero */
  f = (double)t;
  if (f < x)
    f += 1.0;
  if (f == 0.0 && 1.0 / x < 0.0) /* ceil(-0.0) is -0.0 */
    f = -0.0;
  return f;
}

double sqrt(double x) {
  u64 u = dbits(x);
  int i, e;
  double y, sc = 1.0, c = 134217729.0, t, yh, yl, p, pe, q, sc2 = 1.0;
  if (x != x)
    return nan_();
  if (x < 0.0) { /* a domain error (C99 7.12.4.1) */
    errno = EDOM;
    return nan_();
  }
  if (x == 0.0 || isinf_(x))
    return x; /* sqrt(+-0) = +-0 */
  if ((u >> 52 & 0x7ff) == 0) { /* a subnormal: lift it by 2^54, the root by 2^-27 */
    x = x * 18014398509481984.0;
    u = dbits(x);
    sc = 0x1p-27; /* the lift was 2^54, so the root 2^27 */
  }
  /* Near the top of the range the correction's y*y can overflow to inf (the
     Newton y is still ~1e-9 off, so y*y passes the overflow boundary): scale x
     down by 2^512, exact, and the result back up by 2^256 */
  if ((int)(u >> 52 & 0x7ff) >= 1536) {
    x *= 0x1p-512;
    u = dbits(x);
    sc2 = 0x1p256;
  }
  /* 2^(e/2) is within a factor 1.42; Newton squares the error, six steps reach the last bit */
  e = (int)(u >> 52 & 0x7ff) - 1023;
  y = udbl((u64)((e >> 1) + 1023) << 52);
  for (i = 0; i < 6; i++)
    y = (y + x / y) * 0.5;
  /* One double-double correction for correct rounding: Dekker's exact product y*y (p + pe),
   * the residual (x - p) - pe, then one Newton step within 2^-100 of the root */
  t = y * c; yh = t - (t - y); yl = y - yh;
  p = y * y;
  pe = ((yh * yh - p) + yh * yl + yl * yh) + yl * yl;
  q = (x - p) - pe;
  return (y + q / (2.0 * y)) * sc * sc2;
}

double frexp(double x, int *e) {
  u64 u = dbits(x);
  if (x == 0.0 || !finite_(x)) {
    *e = 0;
    return x;
  }
  if ((u >> 52 & 0x7ff) == 0) { /* a subnormal: x = j * 2^-1074 with j below 2^52.
    ldexp lifts it to an integer, halving counts the exponent back out (C99 7.12.6.3) */
    double j = fabs(ldexp(x, 1074));
    int k = 0;
    while (j >= 2.0) {
      j *= 0.5;
      k++;
    }
    *e = k - 1073;
    j *= 0.5;
    return (u & 0x8000000000000000ULL) ? -j : j;
  }
  *e = (int)(u >> 52 & 0x7ff) - 1022; /* x = m * 2^*e, m in [0.5, 1) */
  return udbl((u & 0x8000000000000000ULL) | (u & 0x000fffffffffffffULL) | 0x3fe0000000000000ULL);
}

double ldexp(double x, int k) {
  u64 u = dbits(x);
  u64 m, dropped, half;
  int e, q, s;
  if (x == 0.0 || !finite_(x))
    return x;
  /* Guard the exponent before it is touched: at these k the result of every finite
     x is settled (C99 7.12.6.5p2), since 2^-1074 * 2^2098 is above the largest
     finite value and (1-2^-53) * 2^1024 * 2^-2099 is below half the smallest
     subnormal, so the result is +-inf or +-0 whatever x is. */
  if (k >= 2098)
    return udbl((u & 0x8000000000000000ULL) | D_INF);
  if (k <= -2099)
    return udbl(u & 0x8000000000000000ULL);
  e = (int)(u >> 52 & 0x7ff);
  m = (u & 0x000fffffffffffffULL) | (e ? 0x0010000000000000ULL : 0);
  q = (e ? e - 1075 : -1074) + k; /* the value is m * 2^q, m in [2^52, 2^53) */
  while (m < 0x0010000000000000ULL) { /* a subnormal input: lift m, exactly */
    m <<= 1;
    q--;
  }
  if (q >= -1074) { /* a normal result: q + 1075 is the exponent field */
    if (q >= 972) /* m reaches 2^52 * 2^972 = 2^1024, past the largest finite value */
      return udbl((u & 0x8000000000000000ULL) | D_INF);
    return udbl((u & 0x8000000000000000ULL) | (u64)(q + 1075) << 52 |
                (m & 0x000fffffffffffffULL));
  }
  /* A subnormal result: round m * 2^q to a multiple of 2^-1074, ties to even
     (C99 7.12.6.5 and F.9.3) */
  s = -1074 - q;
  if (s >= 54 || (s == 53 && m == 0x0010000000000000ULL))
    return udbl(u & 0x8000000000000000ULL);
  if (s == 53) /* m is past the half, so one step up */
    return udbl((u & 0x8000000000000000ULL) | 1);
  dropped = m & ((1ULL << s) - 1);
  half = 1ULL << (s - 1);
  m >>= s;
  if (dropped > half || (dropped == half && (m & 1)))
    m += 1;
  return udbl((u & 0x8000000000000000ULL) | m);
}

double fmod(double x, double y) {
  double r, t;
  int k;
  if (y != y || isinf_(x))
    return nan_();
  if (y == 0.0) { /* a domain error (C99 7.12.10.1) */
    errno = EDOM;
    return nan_();
  }
  if (isinf_(y))
    return x;
  if (fabs(x) < fabs(y))
    return x; /* the remainder is x itself, sign included */
  r = fabs(x);
  y = fabs(y);
  /* Subtract the largest y * 2^k not more than r; both are exact and within a factor of
   * two, so the subtraction is exact (Sterbenz) and each step halves r: the remainder itself */
  while (r >= y) {
    /* The exponent field alone is 0 for a subnormal y, giving k = 0 and a t far
     * below r: r -= t would never change r and the loop would not end. frexp
     * normalises; k stays >= 0 so y * 2^k remains exact (F.9.3.2). */
    { int er, ey; frexp(r, &er); frexp(y, &ey); k = er - ey; if (k < 0) k = 0; }
    t = ldexp(y, k);
    if (t > r)
      t = ldexp(y, k - 1);
    r -= t;
  }
  return sgn(x) * r;
}

double exp(double x) {
  const double ln2hi = 0.693145751953125; /* the part of ln 2 whose product with a
                                             count is exact */
  const double ln2lo = 1.42860682030941723212e-06;
  double r, term, sum;
  int k, n;
  if (isinf_(x))
    return x > 0.0 ? x : 0.0; /* exp(+inf) is +inf; exp(-inf) is +0 (C99 F.9.3.1) */
  if (x != x)
    return x;
  if (x == 0.0)
    return 1.0;
  if (x > 710.0) { /* past ln(DBL_MAX) the result overflows anyway; the
                      (int) cast below would overflow for such x */
    errno = ERANGE;
    return __b32_huge_val();
  }
  if (x < -1000.0) { /* the true value rounds to 0; same (int) problem */
    errno = ERANGE;
    return 0.0;
  }
  /* x = k * ln2 + r with |r| <= ln2 / 2, then e^r by its series */
  k = (int)(x / ln2hi + (x >= 0.0 ? 0.5 : -0.5));
  r = (x - k * ln2hi) - k * ln2lo;
  /* Kahan-compensated sum: the plain sum lost the last ulp on e^1 */
  sum = 1.0;
  term = 1.0;
  {
  double comp = 0.0, u, y;
  for (n = 1; n < 60; n++) {
    term *= r / n;
    y = term - comp;
    u = sum + y;
    comp = (u - sum) - y;
    sum = u;
    if (fabs(term) < fabs(sum) * 1e-18)
      break;
  }
  }
  sum = ldexp(sum, k);
  if (isinf_(sum))
    errno = ERANGE; /* overflow (C99 7.12.7.1) */
  return sum;
}

static double two_sum(double a, double b, double *e); /* defined near fma_core */
static double two_prod(double a, double b, double *err); /* defined above pow */
static double rint_core(double x); /* defined with the rounding functions */

static double log_core(double x, double *lo); /* log(x) as (r, *lo) */
double log(double x) { double lo; return log_core(x, &lo) + lo; }
static double log_core(double x, double *lo) {
  double m;
  int e, n;
  *lo = 0.0;
  if (x != x)
    return x;
  if (x == 0.0) { /* a pole error (C99 7.12.7.2) */
    errno = ERANGE;
    return -__b32_huge_val();
  }
  if (!finite_(x))
    return x > 0.0 ? x : nan_(); /* log(-inf) is NaN, not -inf (F.9.3.7) */
  if (x < 0.0) { /* a domain error (C99 7.12.7.2) */
    errno = EDOM;
    return nan_();
  }
  m = frexp(x, &e);
  if (m < 0.70710678118654752) { /* m in [1/sqrt 2, sqrt 2), so |z| <= 0.172 */
    m *= 2.0;
    e -= 1;
  }
  {
    double s, es, z, z2, t, S, E, D, p, e1, q, res, s2, ez, hi, small;
    s = two_sum(m, 1.0, &es); /* s + es = m + 1 exactly */
    z = (m - 1.0) / s;        /* m - 1 is exact by Sterbenz */
    p = two_prod(s, z, &e1);
    ez = ((m - 1.0) - p - e1 - z * es) / s; /* z to 2^-106 relative */
    z2 = z * z;
    t = z;
    S = z;
    D = 0.0;
    E = ez / (1.0 - z2); /* dz moves 2*atanh(z) by 2*ez/(1-z^2) */
    for (n = 1; n < 60; n++) { /* log m = 2 * (z + z^3/3 + z^5/5 + ...) */
      p = two_prod(z2, t, &res); /* z2*t = p + res exactly */
      D = z2 * D - res;          /* D = t - z^(2n+1) exactly */
      t = p;
      q = t / (double)(2 * n + 1);
      p = two_prod((double)(2 * n + 1), q, &e1); /* d*q = p + e1 exactly */
      s2 = two_sum(S, q, &res);                  /* S + q = s2 + res */
      E += ((t - p) - e1 - D) / (double)(2 * n + 1) + res;
      S = s2;
      if (fabs(t) < fabs(S) * 1e-27)
        break;
    }
    p = two_prod((double)e, LN2, &e1); /* e*ln2 = p + e1 exactly */
    hi = two_sum(2.0 * S, p, &res);    /* 2S + e*ln2, one rounding */
    small = res + e1 + 2.0 * E + (double)e * 2.3190468138462996e-17; /* ln2 lo */
    *lo = small;
    return hi;
  }
}

double log10(double x) {
  return log(x) * 0.43429448190325182765;
}

/* exp2/expm1/log1p/log2 (C99 7.12). exp2 = ldexp(exp(f*ln2), n) with x = n + exact f; expm1/log1p keep tiny args via their own series. */

double exp2(double x) {
  double n, f, t, e1, r;
  int k;
  if (isinf_(x))
    return x > 0.0 ? x : 0.0;
  if (x != x)
    return x;
  if (x > 1024.0)
    return __b32_huge_val();
  if (x < -1075.0)
    return x < -1023.0 ? 0.0 : 1.0; /* 2^-1075 rounds to 1, below that to 0 */
  n = rint_core(x);
  f = x - n; /* exact */
  t = two_prod(f, LN2, &e1); /* f*ln2 = t + e1 exactly */
  r = exp(t + e1);
  k = (int)n;
  return ldexp(r, k);
}

double expm1(double x) {
  double u, t, S, E, res, s2;
  int n;
  if (isinf_(x))
    return x > 0.0 ? x : -1.0;
  if (x != x)
    return x;
  if (x == 0.0)
    return x; /* keeps -0 */
  if (x < -0.5 || x > 0.5) {
    u = exp(x);
    return u - 1.0; /* for |x| > 0.5 the subtraction costs at most ~0.5 ulp */
  }
  /* expm1(x) = x + x^2/2 + ...; t is x^n/n!, addition residual into E */
  t = x;
  S = x;
  E = 0.0;
  for (n = 1; n < 40; n++) {
    t *= x / (double)(n + 1); /* t is x^(n+1)/(n+1)! */
    s2 = two_sum(S, t, &res);
    E += res;
    S = s2;
    if (fabs(t) < fabs(S) * 1e-19)
      break;
  }
  return S + E;
}

double log1p(double x) {
  double t, S, E, res, s2, w, q, p, e1;
  int n;
  if (isinf_(x))
    return x > 0.0 ? x : nan_(); /* glibc: log1p(-inf) is NaN, log1p(+inf) = +inf */
  if (x != x)
    return x;
  if (x == 0.0)
    return x; /* keeps -0 */
  if (x < -1.0) {
    errno = EDOM;
    return nan_();
  }
  if (x <= -0.9) {
    w = -x / (1.0 + x);
    return -log1p(w);
  }
  if (x < 0.0625 && x > -0.0625) {
    /* log1p(x) = x - x^2/2 + ...; division and addition residuals into E */
    t = x;
    S = x;
    E = 0.0;
    for (n = 1; n < 80; n++) {
      t = -t * x; /* t is (-1)^n x^(n+1) here */
      q = t / (double)(n + 1);
      p = two_prod((double)(n + 1), q, &e1); /* (n+1)*q = p + e1 exactly */
      s2 = two_sum(S, q, &res);              /* S + q = s2 + res */
      E += (t - p) - e1 + res;               /* lost low parts */
      S = s2;
      if (fabs(q) < fabs(S) * 1e-19)
        break;
    }
    return S + E;
  }
  return log(1.0 + x); /* 1 + x is exact or costs ~0.5 ulp, far from the pole */
}

double log2(double x) {
  static const double IH = 1.4426950408889634;
  static const double IL = 3.734347477733372e-17;
  double r, p, e1;
  if (x == 0.0) {
    errno = ERANGE;
    return -__b32_huge_val();
  }
  if (x < 0.0) {
    errno = EDOM;
    return nan_();
  }
  if (isinf_(x))
    return x;
  if (x != x)
    return x;
  r = log(x);
  p = two_prod(r, IH, &e1);
  return p + (e1 + r * IL); /* r*ln2^-1 with the product residual kept */
}

/* the fractional part keeps the sign of x, so an integral negative x gives -0 */
double modf(double x, double *ip) {
  double t = x < 0.0 ? -floor(-x) : floor(x);
  *ip = t;
  if (t == x) /* integral x: the fraction is a zero with x's sign, -0 included */
    return dbits(x) >> 63 ? -0.0 : 0.0;
  return x - t;
}

/* sinh/cosh/tanh. Below 0.53 the series keep every digit; tanh is odd, saturates to +-1 past 21 (fixes tanh(710)=NaN). */
double sinh(double x) {
  double x2, t;
  if (x != x)
    return x;
  if (x == 0.0)
    return x;
  if (isinf_(x))
    return x;
  if (fabs(x) < 0.53) { /* x + x^3/3! + x^5/5! + ... + x^17/17! */
    x2 = x * x;
    t = 1.0 + x2 * (1.0 / 6.0 + x2 * (1.0 / 120.0 + x2 * (1.0 / 5040.0 +
        x2 * (1.0 / 362880.0 + x2 * (1.0 / 39916800.0 + x2 *
        (1.0 / 6227020800.0 + x2 * (1.0 / 1307674368000.0)))))));
    return x * t;
  }
  {
    double e = exp(x);
    return (e - 1.0 / e) * 0.5;
  }
}

double cosh(double x) {
  double e = exp(x);
  return (e + exp(-x)) * 0.5; /* exp(-x) not 1/e: one rounding less, matches glibc */
}

double tanh(double x) {
  double x2, sh, ch, ax;
  if (x != x)
    return x;
  if (x == 0.0)
    return x;
  if (x > 21.0)
    return 1.0; /* tanh(21) rounds to 1, and so does +inf (F.9.9.3) */
  if (x < -21.0)
    return -1.0;
  ax = fabs(x);
  if (ax < 0.53) { /* sinh/cosh by their series: the quotient keeps every digit */
    x2 = ax * ax;
    sh = 1.0 + x2 * (1.0 / 6.0 + x2 * (1.0 / 120.0 + x2 * (1.0 / 5040.0 +
         x2 * (1.0 / 362880.0 + x2 * (1.0 / 39916800.0 + x2 *
         (1.0 / 6227020800.0 + x2 * (1.0 / 1307674368000.0)))))));
    ch = 1.0 + x2 * (0.5 + x2 * (1.0 / 24.0 + x2 * (1.0 / 720.0 +
         x2 * (1.0 / 40320.0 + x2 * (1.0 / 3628800.0 + x2 *
         (1.0 / 479001600.0 + x2 * (1.0 / 87178291200.0)))))));
    return x * sh / ch; /* tanh is odd: series are in ax, the sign stays on x */
  }
  { /* (e^2x - 1)/(e^2x + 1) on the positive side; e^2x overflows only past 355 */
    double e = exp(2.0 * ax);
    double r = (e - 1.0) / (e + 1.0);
    return x < 0.0 ? -r : r;
  }
}

/* the exact product p + *err of a * b (Dekker's splitting; b32 has no fma) */
static double two_prod(double a, double b, double *err) {
  double p = a * b, t, ah, al, bh, bl;
  *err = 0.0;
  if (!finite_(p))
    return p;
  t = a * 134217729.0; ah = t - (t - a); al = a - ah;
  t = b * 134217729.0; bh = t - (t - b); bl = b - bh;
  if (!finite_(ah) || !finite_(bh))
    return p;
  *err = ((ah * bh - p) + ah * bl + al * bh) + al * bl;
  return p;
}

/* y is an odd integer (F.9.4.4's parity test). (int)y is undefined
   for |y| >= 2^31, and every integer above 2^53 is even, so test y/2 instead. */
static int odd_int(double y) {
  double h = y * 0.5;
  return y == floor(y) && h != floor(h);
}

double pow(double x, double y) {
  double r;
  int neg = 0, n;
  if (x == 1.0 || y == 0.0)
    return 1.0; /* C99 F.9.4.4: pow(1, y) is 1 and pow(x, 0) is 1, even for NaN */
  if (y != y)
    return x == -1.0 && (y == __b32_huge_val() || y == -__b32_huge_val()) ? 1.0
                                                                          : nan_();
  if (x != x)
    return nan_();
  if (x == 1.0 || y == 1.0)
    return y == 1.0 ? x : 1.0;
  if (x == 0.0) { /* a power of zero: +-0 or +-inf, the sign from x and y */
    if (y > 0.0)
      return odd_int(y) ? sgn(x) * 0.0 : 0.0; /* pow(-0, 5e-324) is +0: y is no odd int */
    errno = ERANGE; /* a negative exponent is a pole error (C99 7.12.7.3) */
    /* negative exponent: 1/x is +-inf with the sign of x for an odd integer, else +inf */
    return odd_int(y) ? 1.0 / x : __b32_huge_val();
  }
  if (isinf_(x)) {
    if (x > 0.0)
      return y > 0.0 ? __b32_huge_val() : 0.0;
    if (y > 0.0) /* pow(-inf, pi) is +inf: only an odd integer exponent is negative */
      return odd_int(y) ? -__b32_huge_val() : __b32_huge_val();
    return odd_int(y) ? -0.0 : 0.0;
  }
  if (isinf_(y)) {
    if (x == -1.0)
      return 1.0; /* C99 F.9.4.4: pow(-1, +-inf) is 1 */
    return (fabs(x) > 1.0) == (y > 0.0) ? __b32_huge_val() : 0.0;
  }
  if (x < 0.0) { /* only an integral exponent keeps a negative base real */
    double yi = floor(y);
    if (yi != y) { /* a domain error (C99 7.12.7.3): pow(-1, 0.5) */
      errno = EDOM;
      return nan_();
    }
    r = pow(-x, y);
    return odd_int(y) ? -r : r; /* pow(-0.5, DBL_MAX) is +0: DBL_MAX is an even integer */
  }
  if (y == floor(y) && fabs(y) < 1024.0) { /* pow(2, 1024) overflows: the repeated
     squaring below would stop at the largest finite value, so 1024 goes to the
     exp/log path and comes back as HUGE_VAL (C99 7.12.7.4p3) */
    /* an integral exponent: repeated squaring, tracking the rounding error as a
     * low half (double-double), so rh + rl stays within ~2^-104 of x^n and the
     * reciprocal below rounds as glibc's pow does (1/fl(10^23) was one
     * ulp off 1e-23, so tinyexpr's 1.5e-22 came out an ulp high) */
    double rh = 1.0, rl = 0.0, bh = x, bl = 0.0, e, a;
    n = (int)y;
    if (n < 0) {
      n = -n;
      neg = 1;
    }
    while (n > 0) {
      if (n & 1) {
        a = rh;
        rh = two_prod(a, bh, &e);
        /* a product that overflowed has no low half (rl*bh there was inf) */
        rl = finite_(rh) && finite_(a) && finite_(bh) ? e + rl * bh + a * bl : 0.0;
      }
      a = bh;
      bh = two_prod(a, a, &e);
      bl = finite_(bh) ? e + 2.0 * a * bl : 0.0;
      n >>= 1;
    }
    if (neg) {
      if (!isinf_(rh) && rh != 0.0) {
        /* 1/(rh + rl) to first order in rl/rh */
        r = (1.0 / rh) * (1.0 - rl / rh);
        if (isinf_(r))
          errno = ERANGE; /* x^|n| underflowed: the result overflows */
        else if (r != 0.0 && r < 2.2250738585072014e-308)
          errno = ERANGE; /* subnormal, as the exp/log path below */
        return r;
      }
      /* x^|n| is 0 or inf: the exp/log path below reaches the subnormal or
       * the ERANGE inf (pow(10, -309) squares 10 up to inf) */
    } else {
      r = rh + rl;
      if (isinf_(r)) {
        errno = ERANGE; /* overflow, as pow(10, 400) (C99 7.12.7.3) */
        return r;
      }
      if (r != 0.0)
        return r;
    }
  }
  {
    double t = y * log(x); /* past e^709 the result cannot be finite */
    if (t > 709.0) {
      errno = ERANGE; /* overflow */
      return __b32_huge_val();
    }
    r = exp(t);
    if (r != 0.0 && r < 2.2250738585072014e-308) /* a subnormal: ERANGE, as glibc (underflow) */
      errno = ERANGE;
    return r;
  }
}

#define QPI_HI 0.7853981633974483
#define QPI_LO 3.061616997868383e-17
#define HPI_HI 1.5707963267948966
#define HPI_LO 6.123233995736766e-17
#define PI_HI 3.141592653589793
#define PI_LO 1.2246467991473532e-16

static double dd_sum(double ch, double cl, double S, double E) {
  double res, hi = two_sum(ch, S, &res);
  return hi + (res + cl + E);
}

/* atan(v) for |v|<=0.5, series with every term's residual in *E (S+E to 2^-106). */
static double atan_series(double v, double *E) {
  double v2, t, S, C;
  int n;
  v2 = v * v;
  t = v;
  S = v;
  C = 0.0;
  for (n = 1; n < 64; n++) {
    double q, p, e1, res, s2;
    t *= -v2;
    q = t / (double)(2 * n + 1);
    p = two_prod((double)(2 * n + 1), q, &e1); /* d*q = p + e1 exactly */
    s2 = two_sum(S, q, &res);                  /* S + q = s2 + res exactly */
    C += (t - p) - e1 + res;                   /* this term's lost low part */
    S = s2;
    if (fabs(t) < fabs(S) * 1e-19)
      break;
  }
  *E = C;
  return S;
}

/* atan(u) for 0.5<u<=2 = pi/4 + series((u-1)/(u+1)); pieces exposed for atan2. */
static double atan_mid(double u, double du, double *S, double *E) {
  double s, es, z, p, e1, ez, corr;
  s = two_sum(u, 1.0, &es); /* s + es = u + 1 exactly */
  z = (u - 1.0) / s;        /* u - 1 is exact by Sterbenz */
  p = two_prod(s, z, &e1);
  ez = ((u - 1.0) - p - e1 - z * es) / s; /* z to 2^-106 relative */
  *S = atan_series(z, E);
  *E += ez;
  corr = du * 2.0 / (s * s) / (1.0 + z * z); /* du's change through z */
  *E += corr;
  return dd_sum(QPI_HI, QPI_LO, *S, *E);
}

/* atan(u+du) for u>=0; du folds in atan2's y/x division residual. */
static double atan_pos(double u, double du) {
  double S, E, corr;
  if (u <= 0.5) {
    S = atan_series(u, &E);
    corr = du / (1.0 + u * u);
    return dd_sum(S, 0.0, corr, E);
  }
  if (u <= 2.0)
    return atan_mid(u, du, &S, &E);
  {
    double v = 1.0 / u, p, e1, dv, cv;
    S = atan_series(v, &E); /* atan u = pi/2 - atan(1/u) */
    p = two_prod(u, v, &e1);
    dv = ((1.0 - p) - e1) - du / (u * u); /* 1/(u+du) - v */
    cv = dv / (1.0 + v * v);
    return dd_sum(HPI_HI, HPI_LO, -S, -E - cv);
  }
}

double atan2(double y, double x) {
  double r, S, E;
  int swap = 0;
  if (x != x || y != y) /* one NaN in, one NaN out */
    return x == 0.0 && y != y ? y : x == 0.0 ? x : y != y ? y : x;
  if (x == 0.0) {
    if (isinf_(y)) /* the point sits on the +y or -y axis, its sign from y */
      return y > 0.0 ? HALF_PI : -HALF_PI;
    if (y > 0.0)
      return HALF_PI;
    if (y < 0.0)
      return -HALF_PI;
  /* x and y both +-0: x +0 gives y as a signed zero, x -0 gives +-PI by the
     sign of y (C99 F.9.1.4); sgn() cannot tell -0 from +0, so use the bits */
  return dbits(x) >> 63 ? (dbits(y) >> 63 ? -PI : PI) : y;
  }
  if (y == 0.0)
    return 1.0 / x < 0.0 ? sgn(y) * PI : y;
  if (isinf_(x)) { /* checked first: (inf, inf) is a diagonal, not the axis */
    if (isinf_(y)) /* diagonal: the quadrant of (x, y) fixes the octant */
      return y > 0.0 ? (x > 0.0 ? 0.7853981633974483 : 2.3561944901923448)
                     : (x > 0.0 ? -0.7853981633974483 : -2.3561944901923448);
    return x > 0.0 ? sgn(y) * 0.0 : sgn(y) * PI; /* atan2(-DBL_MAX, inf) is -0 */
  }
  if (isinf_(y))
    return y > 0.0 ? HALF_PI : -HALF_PI; /* atan2(inf, -DBL_MAX) is pi/2: x is finite here */
  swap = fabs(y) > fabs(x);
  if (swap) {
    /* |y| > |x|: the complement, kept in double-double. u = |x/y| < 1, so
       pi/2 - atan(u) is pi/2 - series for u <= 0.5 and pi/4 - series else.
       q = x/y is rounded; dq is the exact residual, so u + dq is x/y */
    double q = x / y, dq, p, e1, u;
    p = two_prod(y, q, &e1);
    dq = ((x - p) - e1) / y;
    u = fabs(q);
    if (q < 0.0)
      dq = -dq; /* the correction belongs to |q| */
    if (u <= 0.5) {
      S = atan_series(u, &E);
      E += dq / (1.0 + u * u);
      r = dd_sum(HPI_HI, HPI_LO, -S, -E);
    } else {
      atan_mid(u, dq, &S, &E);            /* pi/4 + series(u) */
      r = dd_sum(QPI_HI, QPI_LO, -S, -E); /* pi/2 - that = pi/4 - series */
    }
    return x > 0.0 ? sgn(y) * r : sgn(y) * dd_sum(PI_HI, PI_LO, -r, 0.0);
  }
  {
    double q = y / x, du, p, e1;
    p = two_prod(x, q, &e1);
    du = ((y - p) - e1) / x;
    if (q < 0.0)
      du = -du;
    r = atan_pos(fabs(q), du);
    return x > 0.0 ? sgn(y) * r
                   : sgn(y) * dd_sum(PI_HI, PI_LO, -r, 0.0); /* x < 0: quadrant 2 or 3 */
  }
}

/* cos shares sin's and tan's reduction (reduce_pio2, Cody-Waite up to 2^26 and
 * Payne-Hanek past it), so the three agree; before it reduced with one pi/2 and
 * lost most of the digits for arguments above a few thousand */
double cos(double x) {
  int q;
  double r;
  if (x != x || isinf_(x))
    return nan_();
  r = reduce_pio2(x, &q);
  switch (q) {
  case 0:
    return cos_taylor(r);
  case 1:
    return -sin_taylor(r);
  case 2:
    return -cos_taylor(r);
  default:
    return sin_taylor(r);
  }
}

/* near |x|=1 use the half-angle (old atan2(x,sqrt(1-x*x)) cancelled, asin ~350 ulp off). */
static double asin_half(double ax) {
  double s = sqrt((1.0 - ax) * 0.5);
  return atan2(s, sqrt(1.0 - s * s));
}

double asin(double x) {
  double ax;
  if (x != x)
    return x;
  if (x > 1.0 || x < -1.0) { /* a domain error (C99 7.12.5.1) */
    errno = EDOM;
    return nan_();
  }
  ax = fabs(x);
  if (ax == 1.0)
    return sgn(x) * HALF_PI;
  if (ax <= 0.5)
    return atan2(x, sqrt(1.0 - ax * ax));
  return sgn(x) * (HALF_PI - 2.0 * asin_half(ax));
}

double acos(double x) {
  double s, r;
  if (x != x)
    return x;
  if (x > 1.0 || x < -1.0) { /* a domain error (C99 7.12.4.1) */
    errno = EDOM;
    return nan_();
  }
  if (x > 0.5) {
    s = sqrt((1.0 - x) * 0.5);
    return 2.0 * atan2(s, sqrt(1.0 - s * s));
  }
  if (x < -0.5) {
    s = sqrt((1.0 + x) * 0.5);
    r = 2.0 * atan2(s, sqrt(1.0 - s * s));
    return PI - r;
  }
  return HALF_PI - atan2(x, sqrt(1.0 - x * x));
}

/* atanh/asinh/acosh (C99 7.12.4). atanh_small keeps every term's residual and takes du, the exact correction to the argument. */
#define ATAH_HALF_HI 0.5493061443340549  /* atanh(1/2) as a (hi, lo) pair */
#define ATAH_HALF_LO -4.535648617500765e-17

/* 0<=u<=4/5. Above 1/2, atanh u = atanh(1/2)+atanh((u-1/2)/(1-u/2)) reduces the arg to <=1/2, error tracked in dw. */
static double atanh_pos_small(double u, double du) {
  double u2, t, S, E, q, p, e1, res, s2;
  int n;
  if (u > 0.5) {
    double w, N, Dn, r1, e2;
    N = u - 0.5;                      /* exact by Sterbenz */
    Dn = two_sum(1.0, -0.5 * u, &r1); /* 1 - u/2 = Dn + r1 exactly */
    w = N / Dn;
    e2 = two_prod(Dn, w, &e1); /* Dn*w = e2 + e1 exactly */
    /* w's correction: division and Dn residuals, plus the incoming du
     * propagated through dw/du = (3/4)/(1-u/2)^2 = 0.75/(Dn+r1)^2 */
    du = ((N - e2) - e1) / Dn - w * r1 / Dn + du * 0.75 / ((Dn + r1) * (Dn + r1));
    S = two_sum(ATAH_HALF_HI, atanh_pos_small(w, du), &res);
    return S + (res + ATAH_HALF_LO);
  }
  u2 = u * u;
  t = u;
  S = u;
  E = du / (1.0 - u * u);
  for (n = 1; n < 64; n++) {
    t *= u2; /* t is u^(2n+1) here */
    q = t / (double)(2 * n + 1);
    p = two_prod((double)(2 * n + 1), q, &e1); /* d*q = p + e1 exactly */
    s2 = two_sum(S, q, &res);                  /* S + q = s2 + res */
    E += (t - p) - e1 + res;                   /* lost low parts */
    S = s2;
    if (fabs(t) < fabs(S) * 1e-19)
      break;
  }
  return S + E;
}

static double atanh_small(double u, double du) { /* |u| <= 4/5 */
  return u < 0.0 ? -atanh_pos_small(-u, -du) : atanh_pos_small(u, du);
}

double atanh(double x) {
  double ax;
  if (x != x)
    return x;
  if (x == 0.0)
    return x; /* atanh(+-0) = +-0 */
  ax = fabs(x);
  if (ax > 1.0) {
    errno = EDOM; /* a domain error (C99 7.12.4.6) */
    return nan_();
  }
  if (ax == 1.0)
    return sgn(x) * __b32_huge_val();
  if (ax < 1.1920928955078125e-7) /* 2^-23: u^3/3 is below half an ulp of u */
    return x;
  if (ax <= 0.5)
    return atanh_small(x, 0.0);
  return sgn(x) * (0.5 * log((1.0 + ax) / (1.0 - ax)));
}

/* sqrt(1+x^2) for x>=0, Newton-polished to ~2^-106 relative; corrects the argument residual and sqrt's own rounding. */
static double sqrt1p(double x, double *ds) { /* sqrt(1+x^2) = *ret + *ds */
  double p, e1, t, et, s, s2, e2;
  p = two_prod(x, x, &e1);  /* x*x = p + e1 exactly */
  t = two_sum(p, 1.0, &et); /* p + 1 = t + et exactly */
  s = sqrt(t);
  s2 = two_prod(s, s, &e2); /* s*s = s2 + e2 exactly */
  *ds = ((t - s2) - e2 + et + e1) / (2.0 * s);
  return s;
}

double asinh(double x) {
  double ax, q, D, ed, du, p2, e2, s, ds;
  if (x != x)
    return x;
  if (x == 0.0)
    return x; /* asinh(+-0) = +-0 */
  ax = fabs(x);
  if (!finite_(ax))
    return x; /* asinh(+-inf) = +-inf */
  if (ax < 0.0625) {
    double x2 = ax * ax, t = ax, S = ax, E = 0.0, a = 1.0;
    double c, w, res, s2;
    int n;
    for (n = 1; n < 40; n++) {
      a *= -(double)(2 * n - 1) / (double)(2 * n);
      t *= x2; /* t is x^(2n+1) here */
      c = a / (double)(2 * n + 1);
      w = c * t;
      p2 = two_prod(c, t, &e2); /* c*t = p2 + e2 exactly, and w is p2 */
      s2 = two_sum(S, w, &res);
      E += e2 + res;
      S = s2;
      if (fabs(t) < fabs(S) * 1e-19)
        break;
    }
    return sgn(x) * (S + E);
  }
  s = sqrt1p(ax, &ds); /* sqrt(1+x^2) = s + ds to about 2^-106 */
  D = two_sum(1.0, s, &ed); /* 1 + sqrt(1+x^2) = D + ed + ds */
  q = ax / D;
  p2 = two_prod(D, q, &e2);
  du = ((ax - p2) - e2) / D; /* the division residual */
  du -= q * (ed + ds) / D;   /* D and s are only D + ed, s + ds */
  if (ax <= 4.444444444444445) /* q <= 4/5: asinh x = 2*atanh(q) */
    return sgn(x) * (2.0 * atanh_small(q, du));
  /* larger x: asinh x = log((1+q)/(1-q)), 1-q exact by Sterbenz; past 2^52 q rounds to 1.0
     (the formula would divide by 0), so use log(2x); past DBL_MAX/2, log x + log 2. */
  if (ax > 4503599627370496.0) {
    if (ax < 8.9e307)
      return sgn(x) * log(2.0 * ax);
    q = two_sum(log(ax), 0.6931471805599453, &du);
    return sgn(x) * (q + du);
  }
  return sgn(x) * log((1.0 + q) / (1.0 - q));
}

double acosh(double x) {
  double d, s, p, e1, s0, t, et, sq, s2, e3;
  if (x != x)
    return x;
  if (x < 1.0) {
    errno = EDOM; /* a domain error (C99 7.12.4.1) */
    return nan_();
  }
  if (!finite_(x))
    return x;
  if (x < 33.0) {
    /* acosh(1+d) = 2*asinh(sqrt(d/2)); d = x-1 exact by Sterbenz, sqrt Newton-polished. */
    d = x - 1.0;
    if (d == 0.0)
      return 0.0; /* acosh(1) = 0 */
    s0 = sqrt(0.5 * d);
    p = two_prod(s0, s0, &e1);
    s = s0 + ((0.5 * d - p) - e1) / (2.0 * s0);
    return 2.0 * asinh(s);
  }
  /* x >= 33: acosh x = log(x + sqrt(x*x - 1)) via two_prod; past 2^510 log(2x), past DBL_MAX/2 log x + log 2. */
  if (x > 1.0e154) {
    if (x < 8.9e307)
      return log(2.0 * x);
    t = two_sum(log(x), 0.6931471805599453, &et);
    return t + et;
  }
  p = two_prod(x, x, &e1);
  t = two_sum(p, -1.0, &et);
  sq = sqrt(t);
  s2 = two_prod(sq, sq, &e3);
  sq += ((t - s2) - e3 + et + e1) / (2.0 * sq);
  return log(x + sq);
}

float atanhf(float x) { return (float)atanh((double)x); }
double atanhl(double x) { return atanh(x); }
float asinhf(float x) { return (float)asinh((double)x); }
double asinhl(double x) { return asinh(x); }
float acoshf(float x) { return (float)acosh((double)x); }
double acoshl(double x) { return acosh(x); }

float exp2f(float x) { return (float)exp2((double)x); }
double exp2l(double x) { return exp2(x); }
float expm1f(float x) { return (float)expm1((double)x); }
double expm1l(double x) { return expm1(x); }
float log1pf(float x) { return (float)log1p((double)x); }
double log1pl(double x) { return log1p(x); }
float log2f(float x) { return (float)log2((double)x); }
double log2l(double x) { return log2(x); }

/* cbrt (C99 7.12.7). x = m*2^E, w = m*2^(E%3) in [1,8); Newton from bits/3 + 5 steps + 1 Halley. Within 1 ulp. */
double cbrt(double x) {
  double w, c, c3, E;
  u64 u;
  int r, q, sh;
  if (x != x || isinf_(x) || x == 0.0)
    return x;
  if (x < 0.0)
    return -cbrt(-x);
  u = dbits(x);
  r = (int)(u >> 52) & 0x7ff;
  sh = 0;
  if (r == 0) {
    x *= 0x1p57; /* subnormal -> normal, exact */
    u = dbits(x);
    r = (int)(u >> 52) & 0x7ff;
    sh = 57;
  }
  E = (double)((int)r - 1023);
  r = (int)E % 3;
  if (r < 0)
    r += 3;
  q = ((int)E - r) / 3;
  w = ldexp(x, r - (int)E); /* w = m*2^r in [1,8), exact */
  u = dbits(w);
  c = udbl(u / 3 + 0x2aa0000000000000ULL);
  c = (2.0 * c + w / (c * c)) / 3.0;
  c = (2.0 * c + w / (c * c)) / 3.0;
  c = (2.0 * c + w / (c * c)) / 3.0;
  c = (2.0 * c + w / (c * c)) / 3.0;
  c = (2.0 * c + w / (c * c)) / 3.0;
  c3 = c * c * c;
  c = c * (c3 + w + w) / (c3 + c3 + w); /* Halley: leaves only rounding */
  return ldexp(c, q - sh / 3);
}

/* hypot (C99 7.12.10). Scale by the larger magnitude so x*x, y*y cannot overflow; sqrt1p keeps the residuals. */
double hypot(double x, double y) {
  double ax, ay, m, t, r, ds;
  ax = fabs(x);
  ay = fabs(y);
  if (isinf_(ax) || isinf_(ay))
    return __b32_huge_val(); /* an infinite argument wins over NaN */
  if (x != x || y != y)
    return x + y; /* nan wins otherwise, C99 F.10.4.4 */
  if (ax >= ay) {
    m = ax;
    t = ay;
  } else {
    m = ay;
    t = ax;
  }
  if (m == 0.0)
    return 0.0; /* hypot(+-0, +-0) = +0 */
  t = t / m; /* 0 <= t <= 1 */
  r = sqrt1p(t, &ds); /* sqrt(1+t*t) = r + ds to first order */
  return m * (r + ds);
}

float cbrtf(float x) { return (float)cbrt((double)x); }
double cbrtl(double x) { return cbrt(x); }
float hypotf(float x, float y) { return (float)hypot((double)x, (double)y); }
double hypotl(double x, double y) { return hypot(x, y); }

/* erf/erfc (C99 7.12.5). |x|<0.6: Taylor series; else erfc = DLMF 7.9.1 continued fraction (600-term backward recursion), erf = 1-erfc. */
#define TWOSQRTPI 1.1283791670955126 /* 2/sqrt(pi) */
#define SQRTPI 1.7724538509055161 /* 0x1.c5bf891b4ef6bp+0, correctly rounded */
static double erf_series(double x) { /* |x| <= 0.6 */
  double s, es, t, x2, res, p, e1;
  int n;
  s = t = x;
  es = 0.0;
  x2 = x * x;
  for (n = 1; n < 48; n++) {
    t = -t * x2 * (2.0 * n - 1.0) / ((double)n * (2.0 * n + 1.0));
    s = two_sum(s, t, &res);
    es += res;
    if (fabs(t) < fabs(s) * 1e-19)
      break;
  }
  p = two_prod(s, TWOSQRTPI, &e1);
  return p + (e1 + es * TWOSQRTPI);
}
static double erfc_pos(double x) { /* x >= 0.6 */
  double e, f;
  int n;
  e = exp(-x * x);
  if (e == 0.0)
    return 0.0;
  f = 0.0;
  for (n = 600; n >= 1; n--)
    f = 0.5 * n / (x + f);
  return e / (SQRTPI * (x + f));
}
double erf(double x) {
  double a, r;
  if (x != x)
    return x;
  if (x == 0.0)
    return x; /* keeps the sign of -0 */
  if (isinf_(x))
    return x > 0.0 ? 1.0 : -1.0;
  a = fabs(x);
  r = a < 0.6 ? erf_series(a) : 1.0 - erfc_pos(a);
  return x > 0.0 ? r : -r;
}
double erfc(double x) {
  double a, r;
  if (x != x)
    return x;
  if (isinf_(x))
    return x > 0.0 ? 0.0 : 2.0;
  a = fabs(x);
  r = a < 0.6 ? 1.0 - erf_series(a) : erfc_pos(a);
  return x > 0.0 ? r : 2.0 - r;
}
float erff(float x) { return (float)erf((double)x); }
double erfl(double x) { return erf(x); }
float erfcf(float x) { return (float)erfc((double)x); }
double erfcl(double x) { return erfc(x); }

/* lgamma/tgamma (C99 7.12.5). lgamma_core pushes x above 40 with a compensated log_core pair, then Stirling; (double,*lo) is ln|Gamma(x)| to ~1e-18. The approach is fdlibm's. */
static double lgamma_core(double x, double *lo) {
  static const double st[5] = { 1.0 / 12, -1.0 / 360, 1.0 / 1260, -1.0 / 1680, 1.0 / 1188 };
  double r, S = 0.0, E = 0.0, p, e1, e2, q, l, s, c, x3;
  int n, j;
  *lo = 0.0;
  n = 0;
  if (x < 40.0)
    n = (int)(40.0 - x);
  for (j = 0; j < n; j++) {
    s = x + (double)j;
    l = log_core(s, &q);
    two_sum((double)j, x, &e2); /* s + e2 = x + j exactly (x + j rounds) */
    p = two_sum(S, l, &e1);
    E += e1 + q + e2 / s;       /* the shift's error enters log(x + j) */
    S = p;
  }
  x = two_sum(x, (double)n, &e2); /* the shift x + n, with its error */
  l = log_core(x, &q);
  p = two_prod(x - 0.5, l, &e1); /* (x - 1/2) log x = p + e1 exactly */
  if (isinf_(p)) {
    *lo = 0.0;
    return p; /* lgamma overflows where glibc gives +inf (F.9.3.1) */
  }
  q = e1 + (x - 0.5) * q + (l - 0.5 / x) * e2; /* the log's low part, the shift */
  r = two_sum(p, -x, &e1);
  q += e1;
  r = two_sum(r, 0.91893853320467278, &e1); /* ln(2 pi)/2; its low part below */
  q += e1;
  x3 = x * x * x;
  c = st[0] / x + st[1] / x3 + st[2] / (x3 * x * x) + st[3] / (x3 * x3 * x)
    + st[4] / (x3 * x3 * x3);
  p = two_sum(r, c, &e1);
  q += e1;
  r = two_sum(p, -S, &e1); /* subtract the pushed-up logs */
  *lo = q - E + e1 - 3.876022766635678e-17;
  return r;
}

/* zeta(k)/k for k = 2..18: the ln Gamma(1+h) series near h = 0 */
static const double ZC[17] = {
  8.22467033424113203e-01,  4.00685634386531431e-01,
  2.70580808427784536e-01,  2.07385551028673981e-01,
  1.69557176997408188e-01,  1.44049896768846108e-01,
  1.25509669524743045e-01,  1.11334265869564686e-01,
  1.00099457512781806e-01,  9.09540171458290414e-02,
  8.33538405461090037e-02,  7.69325164113521948e-02,
  7.14329462953613298e-02,  6.66687058824204648e-02,
  6.25009551412130382e-02,  5.88239786586845850e-02,
  5.55557676274036141e-02
};

double lgamma(double x) {
  double lo, r, s, q;
  if (x != x)
    return x;
  if (isinf_(x))
    return __b32_huge_val(); /* lgamma(+-inf) = +inf (C99 7.12.5.2) */
  if (x == 1.0 || x == 2.0)
    return 0.0; /* ln Gamma(1) = ln Gamma(2) = 0 exactly (C99 7.12.5.2) */
  if (x <= 0.0) {            /* poles at 0 and the negative integers */
    errno = ERANGE;          /* (C99 F.9.3.1); lgamma(+-0) = +inf */
    if (x == 0.0 || (x < 0.0 && x == floor(x)))
      return __b32_huge_val();
    /* Reflection: ln|G(x)| = ln pi - ln|sin(pi x)| - ln G(1 - x); constants carry their low parts. */
    if (fabs(x) < 1.0e-15) {
      /* pi*x would round (subnormal range): ln|sin(pi x)| = ln pi + ln|x| to
       * within (pi x)^2/6, so ln pi cancels and no product is ever taken. */
      s = -log(fabs(x));
      lo = 0.0;
    } else {
      s = two_sum(1.1447298858494002, -log(fabs(sin(3.1415926535897931 * x))), &q);
      lo = q + 1.0265951162707826e-17; /* the ln pi constant.s own error */
    }
    x = 1.0 - x;
    r = lgamma_core(x, &q);
    lo -= q;                 /* the core's low part, subtracted */
    s = two_sum(s, -r, &q);  /* s - r = s + q exactly */
    return s + (q + lo);     /* one rounding of the whole sum */
  }
  if (x > 0.9 && x < 1.1) { /* ln G(1+h) = -gamma h + sum (-1)^k z(k) h^k / k */
    double h = x - 1.0, p, e, hk, t, s = 0.0, q;
    int k;
    p = two_prod(0.57721566490153286, h, &e); /* gamma as a double-double */
    s = -p;
    lo = -e + 4.942915e-18 * h; /* gamma_lo = -4.942915e-18 */
    hk = h * h;
    for (k = 0; k < 17; k++) {
      t = two_prod(ZC[k], hk, &e);
      s = two_sum(s, (k & 1) ? -t : t, &q);
      lo += q + ((k & 1) ? -e : e);
      hk *= h;
    }
    return s + lo;
  }
  r = lgamma_core(x, &lo);
  return r + lo;
}

double tgamma(double x) {
  double r, m, lo, s, q;
  int k;
  if (x != x)
    return x;
  if (isinf_(x))
    return x > 0.0 ? x : nan_(); /* G(+-inf) = +inf, NaN (C99 F.9.3.1) */
  if (x == 0.0) {                /* pole; keeps the sign of -0 (F.9.3.1) */
    errno = ERANGE;
    return dbits(x) >> 63 ? -__b32_huge_val() : __b32_huge_val();
  }
  if (x < 0.0 && x == floor(x)) { /* pole at the negative integers: NaN */
    errno = EDOM;
    return nan_();
  }
  if (x > 0.0 && x <= 23.0 && x == floor(x)) { /* (x - 1)! exactly */
    r = 1.0;
    for (k = 2; k < (int)x; k++)
      r *= (double)k;
    return r;
  }
  if (x < 0.0) { /* reflection G(x) = pi / (sin(pi x) G(1 - x)) */
    r = fmod(floor(-x), 2.0) == 0.0 ? -1.0 : 1.0;
    s = two_sum(1.1447298858494002, -log(fabs(sin(3.1415926535897931 * x))), &q);
    lo = q + 1.0265951162707826e-17; /* the ln pi constant.s own error */
    x = 1.0 - x;
    m = lgamma_core(x, &q); /* m = ln G(1 - x), q = its low part */
    lo -= q;                /* the core's low part, subtracted */
    s = two_sum(s, -m, &q); /* s - m = s + q exactly */
    m = exp(s);             /* |G(x)| */
    if (!finite_(m))
      return r * __b32_huge_val(); /* |G(x)| overflowed: +-inf with the reflection's sign */
    return r * (m + m * (q + lo));
  }
  q = lgamma_core(x, &lo);
  m = exp(q);
  if (!finite_(m))
    return __b32_huge_val(); /* G(x) overflowed for large x > 0: +inf, not NaN (F.9.3.1) */
  return m + m * lo; /* exp(q) (1 + lo) = exp(q + lo) to within exp's error */
}

float lgammaf(float x) { return (float)lgamma((double)x); }
double lgammal(double x) { return lgamma(x); }
float tgammaf(float x) { return (float)tgamma((double)x); }
double tgammal(double x) { return tgamma(x); }

/* f forms of the older double functions (C99 7.12): compute in double, round once; l forms alias the doubles. */
float fabsf(float x) { return (float)fabs((double)x); }
double fabsl(double x) { return fabs(x); }
float floorf(float x) { return (float)floor((double)x); }
double floorl(double x) { return floor(x); }
float ceilf(float x) { return (float)ceil((double)x); }
double ceill(double x) { return ceil(x); }
float sqrtf(float x) { return (float)sqrt((double)x); }
double sqrtl(double x) { return sqrt(x); }
float sinf(float x) { return (float)sin((double)x); }
double sinl(double x) { return sin(x); }
float cosf(float x) { return (float)cos((double)x); }
double cosl(double x) { return cos(x); }
float tanf(float x) { return (float)tan((double)x); }
double tanl(double x) { return tan(x); }
float asinf(float x) { return (float)asin((double)x); }
double asinl(double x) { return asin(x); }
float acosf(float x) { return (float)acos((double)x); }
double acosl(double x) { return acos(x); }
float atanf(float x) { return (float)atan((double)x); }
double atanl(double x) { return atan(x); }
float atan2f(float x, float y) { return (float)atan2((double)x, (double)y); }
double atan2l(double x, double y) { return atan2(x, y); }
float expf(float x) { return (float)exp((double)x); }
double expl(double x) { return exp(x); }
float logf(float x) { return (float)log((double)x); }
double logl(double x) { return log(x); }
float log10f(float x) { return (float)log10((double)x); }
double log10l(double x) { return log10(x); }
float sinhf(float x) { return (float)sinh((double)x); }
double sinhl(double x) { return sinh(x); }
float coshf(float x) { return (float)cosh((double)x); }
double coshl(double x) { return cosh(x); }
float tanhf(float x) { return (float)tanh((double)x); }
double tanhl(double x) { return tanh(x); }
float fmodf(float x, float y) { return (float)fmod((double)x, (double)y); }
double fmodl(double x, double y) { return fmod(x, y); }
float powf(float x, float y) { return (float)pow((double)x, (double)y); }
double powl(double x, double y) { return pow(x, y); }

/* the rounding functions (C99 7.12.9). Each in its three forms: the double
 * one, an f one (computes in double and rounds once) and an l one
 * (long double is double on b32). |x| below 2^52 goes through a long long; at or
 * above it every double is already an integer. The sign of a zero result is x's. */

#define TWO52 4503599627370496.0 /* 2^52: at it, doubles are integers */

static double rint_core(double x)
{ /* to nearest, ties to even (7.12.9.4) */
  long long t;
  double r, frac;
  if (!finite_(x) || x >= TWO52 || x <= -TWO52)
    return x;
  t = (long long)x; /* truncates toward zero */
  r = (double)t;
  frac = x - r; /* exact: the fraction of x's low bits */
  if (frac > 0.5 || frac < -0.5)
    r += 1.0 * sgn(x);
  else if (frac == 0.5 || frac == -0.5)
    if (t % 2) /* a tie: step to the even neighbour, away from the truncation */
      r += sgn(x);
  if (r == 0.0 && (dbits(x) >> 63))
    r = -0.0;
  return r;
}

double rint(double x) { return rint_core(x); }
float rintf(float x) { return (float)rint_core(x); }
double rintl(double x) { return rint_core(x); }

double nearbyint(double x) { return rint_core(x); }
float nearbyintf(float x) { return (float)rint_core(x); }
double nearbyintl(double x) { return rint_core(x); }

long lrint(double x) { return (long)rint_core(x); }
long lrintf(float x) { return (long)rint_core(x); }
long lrintl(double x) { return (long)rint_core(x); }
long long llrint(double x) { return (long long)rint_core(x); }
long long llrintf(float x) { return (long long)rint_core(x); }
long long llrintl(double x) { return (long long)rint_core(x); }

static double round_core(double x)
{ /* halfway away from zero (7.12.9.6) */
  long long t;
  double r;
  if (!finite_(x) || x >= TWO52 || x <= -TWO52)
    return x;
  t = (long long)x;
  r = (double)t;
  if (fabs(x - r) >= 0.5)
    r += sgn(x);
  if (r == 0.0 && (dbits(x) >> 63))
    r = -0.0;
  return r;
}

double round(double x) { return round_core(x); }
float roundf(float x) { return (float)round_core(x); }
double roundl(double x) { return round_core(x); }

long lround(double x) { return (long)round_core(x); }
long lroundf(float x) { return (long)round_core(x); }
long lroundl(double x) { return (long)round_core(x); }
long long llround(double x) { return (long long)round_core(x); }
long long llroundf(float x) { return (long long)round_core(x); }
long long llroundl(double x) { return (long long)round_core(x); }

double trunc(double x)
{ /* toward zero (7.12.9.8) */
  double r;
  if (!finite_(x) || x >= TWO52 || x <= -TWO52)
    return x;
  r = (double)(long long)x;
  if (r == 0.0 && (dbits(x) >> 63))
    r = -0.0;
  return r;
}
float truncf(float x) { return (float)trunc(x); }
double truncl(double x) { return trunc(x); }

/* copysign (C99 7.12.11.1): the magnitude of x with the sign of y, through
 * the bits, so a NaN's sign and a zero's sign both work. remainder below needs it. */

double copysign(double x, double y)
{
  return udbl((dbits(x) & D_ABSMASK) | (dbits(y) & 0x8000000000000000ULL));
}
float copysignf(float x, float y) { return (float)copysign(x, y); }
double copysignl(double x, double y) { return copysign(x, y); }

/* nan and nextafter and nexttoward (C99 7.12.11.2, 7.12.10.1). nan gives
 * the quiet NaN of F.10.1.1; the string is ignored for now (the payload is
 * implementation-defined) but the signature stays. nextafter walks one bit of
 * the representation toward y: from x == y it gives y (F.9.3, so a zero to a
 * zero keeps y's sign), from a zero it gives the least subnormal of y's sign,
 * and the bit order of a negative number runs backwards, so the step is
 * subtracted there. A step that lands on zero takes y's sign. The f forms walk
 * the 32-bit representation of a float, which b32 keeps as a real float. */

union fbits { unsigned int u; float f; };
static float fbits_to_f(unsigned int u) { union fbits b; b.u = u; return b.f; }
static unsigned int fbits_of_f(float x) { union fbits b; b.f = x; return b.u; }

double nan(const char *s) { (void)s; return udbl(0x7ff8000000000000ULL); }
float nanf(const char *s) { (void)s; return fbits_to_f(0x7fc00000u); }
double nanl(const char *s) { return nan(s); }

static double nextafter_core(double x, double y)
{
  u64 ux, uy;
  if (x != x)
    return x;
  if (y != y)
    return y;
  if (x == y)
    return y; /* F.9.3; for two zeros this keeps y's sign */
  ux = dbits(x);
  uy = dbits(y);
  if ((ux & D_ABSMASK) == 0) /* from a zero: the least subnormal, of y's sign */
    return udbl((uy & 0x8000000000000000ULL) | 1);
  ux += (y > x) ? 1 : -1;
  if (ux >> 63) /* a negative number's bits run backwards: flip the step */
    ux += (y > x) ? -2 : 2;
  /* a step landing on zero keeps x's sign: glibc nextafter(5e-324, -1) = +0 */
  return udbl(ux);
}

double nextafter(double x, double y) { return nextafter_core(x, y); }
double nextafterl(double x, double y) { return nextafter_core(x, y); }

double nexttoward(double x, long double y) { return nextafter_core(x, y); }
double nexttowardl(double x, long double y) { return nextafter_core(x, y); }

static float nextafterf_core(float x, float y)
{
  unsigned int ux, uy;
  if (x != x)
    return x;
  if (y != y)
    return y;
  if (x == y)
    return y;
  ux = fbits_of_f(x);
  uy = fbits_of_f(y);
  if ((ux & 0x7fffffffu) == 0) /* from a zero: the least subnormal */
    return fbits_to_f((uy & 0x80000000u) | 1u);
  ux += (y > x) ? 1u : -1u;
  if (ux >> 31) /* a negative number's bits run backwards */
    ux += (y > x) ? -2u : 2u;
  if ((ux & 0x7fffffffu) == 0 && (uy & 0x80000000u))
    ux |= 0x80000000u;
  return fbits_to_f(ux);
}

float nextafterf(float x, float y) { return nextafterf_core(x, y); }

float nexttowardf(float x, long double y) { return nextafterf_core(x, (float)y); }

/* remainder and remquo (C99 7.12.10.2, 7.12.10.3). The remainder x - n*y
 * is exact. n is the integer nearest to x/y, a halfway case going to the even n.
 * With r = fmod(|x|, |y|) and half = |y|/2: r below half keeps n, above half
 * steps n up, and at the tie the parity of n comes from |x| mod 2|y| being half
 * (even) or three halves (odd); if 2|y| overflows, only n of 0 or 1 is possible
 * and |x| itself tells them apart. remquo's quotient is the low three bits and
 * the sign of x/y (7.12.10.3). */

/* glibc's i386 remquo runs an fprem1 loop and decodes the status word: the
 * quotient is T[k] = (0xef2a60 >> 3k) & 7 with k = C0 + 2*C1 + 4*C3, negated
 * for sign(x)^sign(y). A valid fprem1 leaves the CCs holding |n| mod 8, encoded
 * as TI[m] (the inverse of T); an invalid one (nan or inf operand, or y == 0)
 * raises #IA, clears C1 and keeps C0 and C3, so the stored quotient is the
 * stale state's T[k]. Batch programs call remquo repeatedly, so b32 keeps the
 * same state (it starts at 0, as a fresh process does). */
static const unsigned char rq_T[8] = { 0, 4, 1, 5, 2, 6, 3, 7 };
static const unsigned char rq_TI[8] = { 0, 2, 4, 6, 1, 3, 5, 7 };
static int rq_cc;

static void rq_stale(double x, double y, int *quo)
{
  rq_cc &= ~2; /* an invalid fprem1 clears C1 */
  *quo = ((dbits(x) ^ dbits(y)) >> 63) ? -(int)rq_T[rq_cc] : (int)rq_T[rq_cc];
}

static double remainder_core(double x, double y, int *quo)
{
  double ax, ay, half, r, r1, t;
  if (x != x || y != y) {
    if (quo)
      rq_stale(x, y, quo);
    return nan_();
  }
  if (y == 0.0 || isinf_(x)) { /* a domain error (7.12.10.2); (inf, inf) included */
    errno = EDOM;
    if (quo)
      rq_stale(x, y, quo);
    return nan_();
  }
  if (isinf_(y)) {
    if (quo) {
      rq_cc = 0; /* a valid fprem1 with n = 0 leaves the CCs at 0 */
      *quo = 0;  /* F.9.3: remainder(x, inf) is x, for any finite x */
    }
    return x;
  }
  ax = fabs(x);
  ay = fabs(y);
  half = ay * 0.5; /* exact, except it underflows to 0 for subnormal ay */
  r1 = fmod(x, y); /* exact, the sign of x */
  r = fabs(r1);
  if (r != 0.0 && r == half) { /* half == 0 means ay underflowed: r == 0 is no tie */
    double twoy = ay + ay;
    t = isinf_(twoy) ? ax : fmod(ax, twoy);
    if (t != half) /* an odd n: step one away from zero */
      r1 -= copysign(ay, x);
  } else if (r > half) {
    r1 -= copysign(ay, x);
  }
  if (quo) {
    /* The stored quotient is sign(x/y) times |n| mod 8, 0 for a zero n. x/y
     * alone is not enough once |x/y| >= 2^53 (the division alone is inexact);
     * instead f = fmod(x, 8y) gives f - r1 = (n - 8T)*y exactly, T =
     * trunc(x/(8y)), so rint((f - r1)/y) recovers n - 8T, which is n mod 8
     * for n >= 0 and n mod 8 - 8 for n < 0 (-8 meaning n mod 8 == 0). When
     * 8y overflows, |x/y| < 9 and rint(x/y) is the quotient itself. */
    int s = (int)((dbits(x) >> 63) ^ (dbits(y) >> 63));
    int m;
    if (isinf_(y * 8.0))
      m = (int)fmod(fabs(rint_core(x / y)), 8.0);
    else {
      int j = (int)rint((fmod(x, y * 8.0) - r1) / y); /* in -8..7 */
      if (j == 8 || j == -8)
        j = 0; /* n mod 8 == 0 with the truncation on the other side */
      m = j < 0 ? -j : j; /* |n| mod 8 */
    }
    *quo = s ? -m : m;
    rq_cc = rq_TI[m]; /* the valid fprem1 leaves the CCs holding |n| mod 8 */
  }
  return r1;
}

double remainder(double x, double y) { return remainder_core(x, y, 0); }
float remainderf(float x, float y) { return (float)remainder_core(x, y, 0); }
double remainderl(double x, double y) { return remainder_core(x, y, 0); }

double remquo(double x, double y, int *q) { return remainder_core(x, y, q); }
float remquof(float x, float y, int *q) { return (float)remainder_core(x, y, q); }
double remquol(double x, double y, int *q) { return remainder_core(x, y, q); }

/* fdim, fmax, fmin (C99 7.12.12) and fma (7.12.13.4). */

double fdim(double x, double y) {
  if (x != x || y != y)
    return x + y; /* a NaN argument gives a NaN (F.10.9.1) */
  if (x > y)
    return x - y;
  return 0.0; /* +0 when x <= y, never -0 (7.12.12.1) */
}
float fdimf(float x, float y) { return (float)fdim((double)x, (double)y); }
double fdiml(double x, double y) { return fdim(x, y); }

double fmax(double x, double y) {
  if (x != x)
    return y; /* a NaN argument gives the other one (F.10.9.2) */
  if (y != y)
    return x;
  return x >= y ? x : y; /* equal zeros give x: the glibc -m32 order, fmax(-0,+0) = -0 */
}
float fmaxf(float x, float y) { return (float)fmax((double)x, (double)y); }
double fmaxl(double x, double y) { return fmax(x, y); }

double fmin(double x, double y) {
  if (x != x)
    return y;
  if (y != y)
    return x;
  return x <= y ? x : y; /* equal zeros give x: the glibc -m32 order, fmin(+0,-0) = +0 */
}
float fminf(float x, float y) { return (float)fmin((double)x, (double)y); }
double fminl(double x, double y) { return fmin(x, y); }

/* fma rounds once (C99 F.10.6.1). frexp lifts x and y to integer-valued
 * doubles xs, ys in [2^52, 2^53), so their exact product p + e never overflows
 * and e, from Dekker's split by 2^27+1, is p's exact rounding error. z joins
 * at the product's scale through zs = z * 2^-sp; s1 = p + zs rounds once and
 * its exact error err1 joins e, and ldexp scales the sum back. Rounding only
 * happens where the true sum cannot see it: err1 + e is a sum of two integers
 * (e is one because xs and ys are, and p a multiple of 2^52), and s1 + c
 * drops at most the bits of a subnormal result. */

/* two_prod at the top of the file gives the exact product p + e of two doubles
 * (Dekker's split by 2^27+1); two_sum gives the exact error of a + b. */

static double two_sum(double a, double b, double *e) {
  double s = a + b;
  double bb = s - a;
  *e = (a - (s - bb)) + (b - bb);
  return s;
}

static double fma_core(double x, double y, double z) {
  int ex, ey, sp;
  double xs, ys, p, e, zs, s1, err1, c, r;
  u64 psign;

  if (x != x || y != y || z != z)
    return nan_();
  psign = (dbits(x) ^ dbits(y)) & 0x8000000000000000ULL;
  if (isinf_(x) || isinf_(y)) {
    if (x == 0.0 || y == 0.0)
      return nan_(); /* inf * 0 (7.12.13.4p3) */
    if (isinf_(z) && ((dbits(z) ^ psign) & 0x8000000000000000ULL))
      return nan_(); /* an infinite product against an opposite infinite z */
    return udbl(psign | D_INF);
  }
  if (x == 0.0 || y == 0.0) {
    if (z == 0.0) /* a zero product against a zero z: -0 only where both are negative (RN) */
      return ((psign & dbits(z)) & 0x8000000000000000ULL) ? udbl(0x8000000000000000ULL)
                                                          : 0.0;
    return z; /* a zero product leaves z, subnormal and all, alone */
  }
  if (isinf_(z))
    return z; /* a finite product cannot touch an infinite z */
  x = fabs(x);
  y = fabs(y);
  xs = ldexp(frexp(x, &ex), 53); /* x = xs * 2^(ex-53), xs an integer */
  ys = ldexp(frexp(y, &ey), 53);
  sp = ex + ey - 106; /* x*y = (p + e) * 2^sp */
  p = two_prod(xs, ys, &e);
  if (!finite_(p))
    return udbl(psign | D_INF); /* the product overflowed: it carries its own sign (F.9.6) */
  if (psign) { /* the finite path must keep the product's sign: p + e = x*y exactly */
    p = -p;
    e = -e;
  }
  zs = ldexp(z, -sp);
  if (isinf_(zs))
    return z; /* z * 2^-sp overflowed: z is then above 2^916 times the product,
                 so the sum rounds to z itself (F.9.6) */
  if (zs == 0.0) /* z fell below the product's scale: it is 2^1125 below an
                    ulp of it and cannot move the result */
    return ldexp(p + e, sp);
  s1 = two_sum(p, zs, &err1);
  c = err1 + e;
  r = s1 + c;
  return ldexp(r, sp);
}

double fma(double x, double y, double z) { return fma_core(x, y, z); }
float fmaf(float x, float y, float z) { return (float)fma_core((double)x, (double)y, (double)z); }
double fmal(double x, double y, double z) { return fma_core(x, y, z); }

/* ilogb, logb (C99 7.12.6.5, 7.12.6.6), scalbn, scalbln
 * (7.12.6.12, 7.12.6.13). frexp already lifts subnormals out, so the
 * exponent is one subtraction away; scalbn is ldexp, which rounds once
 * (ties to even), subnormals included. */

int ilogb(double x) {
  int e;
  double f = frexp(x, &e);
  if (f == 0.0)
    return FP_ILOGB0; /* x is +-0 (7.12.6.5p2) */
  if (x != x)
    return FP_ILOGBNAN;
  if (!finite_(x))
    return FP_ILOGBMAX; /* inf: larger than any real exponent */
  return e - 1;
}
int ilogbf(float x) { return ilogb((double)x); }
int ilogbl(double x) { return ilogb(x); }

double logb(double x) {
  int e;
  double f = frexp(x, &e);
  if (f == 0.0)
    return udbl(D_INF | 0x8000000000000000ULL); /* both zeros give -inf */
  if (isinf_(x))
    return udbl(D_INF); /* 7.12.6.6: logb(+-inf) is +inf, whatever the sign */
  if (x != x)
    return x; /* NaN stays NaN */
  return (double)(e - 1);
}
float logbf(float x) { return (float)logb((double)x); }
double logbl(double x) { return logb(x); }

double scalbn(double x, int n) { return ldexp(x, n); }
float scalbnf(float x, int n) { return (float)ldexp((double)x, n); }
double scalbnl(double x, int n) { return ldexp(x, n); }
double scalbln(double x, long n) { return ldexp(x, (int)n); }
float scalblnf(float x, long n) { return (float)ldexp((double)x, (int)n); }
double scalblnl(double x, long n) { return ldexp(x, (int)n); }

/* classification (C99 7.12.11) and the missing frexp/modf
 * pieces. long double is double on b32, so one set of
 * functions covers all three types; the f forms convert once. */

int fpclassify(double x) {
  u64 u;
  if (x != x)
    return FP_NAN;
  if (isinf_(x))
    return FP_INFINITE;
  if (x == 0.0)
    return FP_ZERO;
  u = dbits(x);
  if ((u >> 52 & 0x7ff) == 0)
    return FP_SUBNORMAL;
  return FP_NORMAL;
}
int isinf(double x) { return isinf_(x); }
int isfinite(double x) { return finite_(x); }
int isnormal(double x) { return fpclassify(x) == FP_NORMAL; }
int signbit(double x) { return (int)(dbits(x) >> 63); }
/* float forms for the two macros that classify per type: a promoted float
 * subnormal looks normal in double, but the 2^-126 threshold tells the two apart,
 * because every float subnormal is below it and every float normal at or above. */
int _fpclassifyf(float x) {
  double ax = (double)x;
  if (ax != ax)
    return FP_NAN;
  if (isinf_(ax))
    return FP_INFINITE;
  if (ax == 0.0)
    return FP_ZERO;
  if (ax < 0.0)
    ax = -ax;
  if (ax < 1.1754943508222875e-38) /* 2^-126, FLT_MIN */
    return FP_SUBNORMAL;
  return FP_NORMAL;
}
int _isnormalf(float x) {
  double ax = (double)x;
  if (ax < 0.0)
    ax = -ax;
  return (ax >= 1.1754943508222875e-38 && ax <= 3.4028234663852886e38) ? 1 : 0;
}

float modff(float x, float *ip) {
  double t;
  float f = (float)modf((double)x, &t);
  if (ip)
    *ip = (float)t;
  return f;
}
/* b32cc keeps long double a distinct type (same layout), so the
 * pointer needs an explicit cast to reach modf's double* */
long double modfl(long double x, long double *ip) {
  double t;
  double f = modf((double)x, &t);
  if (ip)
    *(double *)ip = t;
  return (long double)f;
}
float frexpf(float x, int *e) { return (float)frexp((double)x, e); }
double frexpl(double x, int *e) { return frexp(x, e); }
float ldexpf(float x, int k) { return (float)ldexp((double)x, k); }
double ldexpl(double x, int k) { return ldexp(x, k); }
