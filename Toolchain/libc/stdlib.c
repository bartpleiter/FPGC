/* stdlib.c: exit, abort and the C99 7.20 numbers. */
#include <errno.h>
#include <inttypes.h> /* imaxabs/imaxdiv/strtoimax */
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include <stdio.h>

extern void __b32_exit(int status); /* b32cc's runtime */

extern const unsigned char *__b32_disk_lookup(const char *, size_t *); /* disk.c */

/* atexit/on_exit (C99 7.20.4): the handlers run in exit(), in reverse order
 * of registration; on_exit handlers also get the status and their argument. */
#define ATEXIT_MAX 32
struct __b32_xent {
    void (*fn)(void);
    void *arg;
    int onexit;
};
static struct __b32_xent __b32_xtab[ATEXIT_MAX];
static int __b32_nx;

int atexit(void (*fn)(void)) {
    if (__b32_nx >= ATEXIT_MAX)
        return -1;
    __b32_xtab[__b32_nx].fn = fn;
    __b32_xtab[__b32_nx].arg = 0;
    __b32_xtab[__b32_nx].onexit = 0;
    __b32_nx++;
    return 0;
}

int on_exit(void (*fn)(int, void *), void *arg) {
    if (__b32_nx >= ATEXIT_MAX)
        return -1;
    __b32_xtab[__b32_nx].fn = (void (*)(void))fn;
    __b32_xtab[__b32_nx].arg = arg;
    __b32_xtab[__b32_nx].onexit = 1;
    __b32_nx++;
    return 0;
}

void exit(int status) { /* with the disk's .heap-stats, the heap's counters on stderr */
    unsigned long live, peak, high; size_t n;
    if (__b32_disk_lookup(".heap-stats", &n)) {
        __b32_heap_stats(&live, &peak, &high);
        fprintf(stderr, "heap: peak %lu high-water %lu\n", peak, high);
    }
    while (__b32_nx > 0) { /* reverse order of registration (C99 7.20.4.2) */
        struct __b32_xent *x = &__b32_xtab[--__b32_nx];
        if (x->onexit)
            ((void (*)(int, void *))x->fn)(status, x->arg);
        else
            x->fn();
    }
    __b32_exit(status);
}
void abort(void) { __b32_exit(134); }

int abs(int x) { return x < 0 ? -x : x; }
long labs(long x) { return x < 0 ? -x : x; }
long long llabs(long long x) { return x < 0 ? -x : x; }

div_t div(int numer, int denom) {
    div_t d;
    d.quot = numer / denom;
    d.rem = numer % denom;
    return d;
}

ldiv_t ldiv(long numer, long denom) {
    ldiv_t d;
    d.quot = numer / denom;
    d.rem = numer % denom;
    return d;
}

lldiv_t lldiv(long long numer, long long denom) {
    lldiv_t d;
    d.quot = numer / denom;
    d.rem = numer % denom;
    return d;
}

/* The strtol family's common parse (C99 7.20.1.3.4): skips whitespace, the
 * sign and a "0x" prefix; *val is the parsed magnitude in unsigned long long
 * (wrapped, mod 2^64) and *overflow64 says the true magnitude exceeded it. */
static void __b32_strtox(const char *s, char **end, int base,
                         unsigned long long *val, int *overflow64, int *neg) {
    const char *p = s;
    const char *noconv = s; /* where *end points if no digit is parsed */
    int d;
    while (isspace((unsigned char)*p))
        p++;
    *neg = 0;
    if (*p == '-') {
        *neg = 1;
        p++;
    } else if (*p == '+')
        p++;
    if (base == 16 && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
        noconv = p + 1; /* point end at the x */
        p += 2;
    }
    else if (base == 0) {
        if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
            base = 16;
            noconv = p + 1;
            p += 2;
        }
        else if (p[0] == '0')
            base = 8;
        else
            base = 10;
    }
    if (base < 2 || base > 36) {
        if (end)
            *end = (char *)s;
        *val = 0;
        *overflow64 = 0;
        return;
    }
    {
        unsigned long long acc = 0;
        int overflow = 0;
        int any = 0;
        while (*p) {
            d = *p >= '0' && *p <= '9' ? *p - '0'
                : *p >= 'a' && *p <= 'z' ? *p - 'a' + 10
                : *p >= 'A' && *p <= 'Z' ? *p - 'A' + 10
                : -1;
            if (d < 0 || d >= base)
                break;
            any = 1;
            if (!overflow) {
                if (acc > (ULLONG_MAX - (unsigned long long)d) / (unsigned long long)base) {
                    overflow = 1;
                    acc = ULLONG_MAX; /* saturate, so the wrappers' limit
                                         checks catch overflow in any base
                                         (C99 7.20.1.4p8: ERANGE) */
                }
                else
                    acc = acc * (unsigned long long)base + (unsigned long long)d;
            }
            p++;
        }
        if (!any) {
            if (end)
                *end = (char *)noconv;
            *val = 0;
            *overflow64 = 0;
            return;
        }
        if (end)
            *end = (char *)p;
        *val = acc;
        *overflow64 = overflow;
    }
}

long strtol(const char *s, char **end, int base) {
    unsigned long long acc;
    int overflow64, neg;
    (void)overflow64;
    __b32_strtox(s, end, base, &acc, &overflow64, &neg);
    if (!neg && acc > (unsigned long long)LONG_MAX) {
        errno = ERANGE;
        return LONG_MAX;
    }
    if (neg && acc > (unsigned long long)LONG_MAX + 1) { /* (ull)abs(LONG_MIN) */
        errno = ERANGE;
        return LONG_MIN;
    }
    return neg ? -(long)acc : (long)acc;
}

unsigned long strtoul(const char *s, char **end, int base) {
    unsigned long long acc;
    int overflow64, neg;
    __b32_strtox(s, end, base, &acc, &overflow64, &neg);
    if (overflow64 || (!neg && acc > (unsigned long long)ULONG_MAX)) {
        errno = ERANGE;
        return ULONG_MAX;
    }
    return neg ? (unsigned long)(-(long long)acc) : (unsigned long)acc;
}

long long strtoll(const char *s, char **end, int base) {
    unsigned long long acc;
    int overflow64, neg;
    __b32_strtox(s, end, base, &acc, &overflow64, &neg);
    if (!neg && acc > (unsigned long long)LLONG_MAX) {
        errno = ERANGE;
        return LLONG_MAX;
    }
    if (neg && acc > (unsigned long long)(-LLONG_MAX - 1)) { /* (ull)(LLONG_MIN) */
        errno = ERANGE;
        return LLONG_MIN;
    }
    return neg ? -(long long)acc : (long long)acc;
}

unsigned long long strtoull(const char *s, char **end, int base) {
    unsigned long long acc;
    int overflow64, neg;
    __b32_strtox(s, end, base, &acc, &overflow64, &neg);
    if (overflow64) {
        errno = ERANGE;
        return ULLONG_MAX;
    }
    return neg ? (unsigned long long)(-(long long)acc) : acc;
}

/* C99 7.20.2 / 7.20.1.3 imax family; intmax_t is long long here. */
intmax_t imaxabs(intmax_t n) { return n < 0 ? -n : n; }

imaxdiv_t imaxdiv(intmax_t numer, intmax_t denom) {
    imaxdiv_t r;
    r.quot = numer / denom;
    r.rem = numer % denom;
    return r;
}

intmax_t strtoimax(const char *s, char **end, int base) {
    return strtoll(s, end, base);
}

/* uintmax_t is uint64_t here. */
uintmax_t strtoumax(const char *s, char **end, int base) {
    return strtoull(s, end, base);
}

int atoi(const char *s) { return (int)strtol(s, NULL, 10); }
long atol(const char *s) { return strtol(s, NULL, 10); }
long long atoll(const char *s) { return strtoll(s, NULL, 10); }
double atof(const char *s) { return strtod(s, NULL); } /* for Doom */

/* system() (for Doom): there is no shell on this machine, so it fails
 * the way POSIX lets an implementation that cannot do it fail: -1 with EACCES,
 * and no child is started. */
int system(const char *command)
{
    (void)command;
    errno = EACCES;
    return -1;
}

/* C99 7.20.2.2's example rand: the sequence the tests fix (glibc's differs) */
static unsigned long __b32_rand_next = 1;

void srand(unsigned seed) { __b32_rand_next = (unsigned long)seed; }

int rand(void) {
    __b32_rand_next = __b32_rand_next * 1103515245UL + 12345UL;
    return (int)((unsigned int)(__b32_rand_next / 65536UL) % 32768UL);
}


static void qswap(char *x, char *y, size_t es)
{
    char tmp[64];
    while (es > sizeof tmp) { /* element bigger than the buffer: swap in chunks */
        memmove(tmp, x, sizeof tmp);
        memmove(x, y, sizeof tmp);
        memmove(y, tmp, sizeof tmp);
        x += sizeof tmp;
        y += sizeof tmp;
        es -= sizeof tmp;
    }
    memmove(tmp, x, es);
    memmove(x, y, es);
    memmove(y, tmp, es);
}

/* The fallback when the merge buffer cannot be had: median-of-three quicksort
 * with a Dutch-flag partition (equal elements cost linear time, so runs of
 * equal keys stay fast) and an insertion sort for short runs. It needs no
 * memory of its own; it is only slower than the merge above. */
static void qsort_inplace(char *a, long lo, long hi, size_t es,
                          int (*cmp)(const void *, const void *))
{
    long i, j, mid, lt, gt;
    while (hi - lo >= 12) {
        mid = lo + (hi - lo) / 2; /* sort a[lo], a[mid], a[hi] */
        if (cmp(a + mid * es, a + lo * es) < 0)
            qswap(a + mid * es, a + lo * es, es);
        if (cmp(a + hi * es, a + mid * es) < 0)
            qswap(a + hi * es, a + mid * es, es);
        if (cmp(a + mid * es, a + lo * es) < 0)
            qswap(a + mid * es, a + lo * es, es);
        qswap(a + mid * es, a + hi * es, es); /* the median is the pivot, at a[hi] */
        lt = lo;
        gt = hi - 1;
        for (i = lo; i <= gt;) {
            int c = cmp(a + i * es, a + hi * es);
            if (c < 0) {
                qswap(a + i * es, a + lt * es, es);
                lt++;
                i++;
            } else if (c > 0) {
                qswap(a + i * es, a + gt * es, es);
                gt--;
            } else
                i++;
        }
        /* [lo, lt) < pivot, [lt, gt] = pivot, (gt, hi) > pivot, a[hi] = pivot */
        qswap(a + hi * es, a + (gt + 1) * es, es); /* pivot after the equal run */
        if (lt - 1 - lo <= hi - (gt + 2)) {
            qsort_inplace(a, lo, lt - 1, es, cmp);
            lo = gt + 2;
        } else {
            qsort_inplace(a, gt + 2, hi, es, cmp);
            hi = lt - 1;
        }
    }
    for (i = lo + 1; i <= hi; i++) /* insertion sort the short run */
        for (j = i; j > lo && cmp(a + j * es, a + (j - 1) * es) < 0; j--)
            qswap(a + j * es, a + (j - 1) * es, es);
}

void qsort(void *base, size_t n, size_t size,
           int (*cmp)(const void *, const void *)) {
    char *a = base, *tmp;
    size_t width, lo, mid, hi, i, j, k, w;
    if (n < 2)
        return;
    char t[64]; /* stable insertion sort for short runs: the order the merge below gives */
    if (n <= 12 && size <= sizeof t) {
        for (i = 1; i < n; i++) {
            memmove(t, a + i * size, size);
            for (j = i; j > 0 && cmp(a + (j - 1) * size, t) > 0; j--) memmove(a + j * size, a + (j - 1) * size, size);
            memmove(a + j * size, t, size);
        }
        return;
    }
    tmp = malloc(n * size);
    if (!tmp) {
        qsort_inplace(base, 0, (long)n - 1, size, cmp); /* still sorts, without memory */
        return;
    }
    for (width = 1; width < n; width *= 2) {
        for (i = 0; i < n; i += 2 * width) {
            lo = i;
            mid = (i + width < n) ? i + width : n;
            hi = (i + 2 * width < n) ? i + 2 * width : n;
            for (j = lo, k = mid, w = lo; w < hi; w++) {
                if (j < mid && (k >= hi || cmp(a + j * size, a + k * size) <= 0)) {
                    memmove(tmp + w * size, a + j * size, size);
                    j++;
                } else {
                    memmove(tmp + w * size, a + k * size, size);
                    k++;
                }
            }
            memmove(a + lo * size, tmp + lo * size, (hi - lo) * size);
        }
    }
    free(tmp);
}

void *bsearch(const void *key, const void *base, size_t n, size_t size,
              int (*cmp)(const void *, const void *)) {
    const char *b = base;
    size_t lo = 0, hi = n, mid;
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (cmp(key, b + mid * size) < 0)
            hi = mid;
        else if (cmp(key, b + mid * size) > 0)
            lo = mid + 1;
        else
            return (void *)(b + mid * size);
    }
    return NULL;
}

/* getenv: FPGC has no environment yet, so there are no variables to find:
 * every lookup fails cleanly (NULL) until a later step gives it one. */
char *getenv(const char *name) {
    (void)name;
    return NULL;
}

#ifdef __B32P4__ /* exact strtod (C99 7.20.1.3). The digits go into a
 * base-2^32 bignum; each rounding decision compares sdM*10^e against c*2^r
 * by scaling both to integers. No malloc; e clamped to [-580, 400]. */
#define SD_NW 128
#define SD_DIG 256 /* digits kept; the rest only set the sticky bit */
static unsigned long sdM[SD_NW] = {0}; /* the digits, least significant word first */
static unsigned long sdA[SD_NW] = {0}, sdB[SD_NW] = {0}; /* BSS is not zeroed here */
static int sd_top, sd_topA; /* top word of sdM / of sdA */
static int sd_e;            /* the value is sdM * 10^sd_e */

/* b = b << n (n >= 0); *t is the top word of b on entry and of the result on
 * exit, so the words above it may hold anything: this loader does not zero BSS. */
static void sd_shl(unsigned long *b, int *t, int n) {
    int i, top = *t + ((n + 31) >> 5); /* a left shift moves the top this far */
    for (i = *t + 1; i < SD_NW; i++)
        b[i] = 0; /* above the top the words hold anything: BSS is not zeroed */
    if (top > SD_NW - 1)
        top = SD_NW - 1;
    while (n > 0) {
        int k = n < 32 ? n : 32;
        unsigned long carry = 0;
        for (i = 0; i <= top; i++) { /* above the top the value is zero */
            unsigned long w = b[i];
            unsigned long nc = k == 32 ? w : w >> (32 - k);
            b[i] = k == 32 ? carry : (w << k) | carry;
            carry = nc;
        }
        n -= k;
    }
    while (top > 0 && !b[top])
        top--;
    *t = top;
}

/* b *= 5, in 32-bit steps: a 64-bit multiply is many instructions here. */
static void sd_mul5(unsigned long *b, int *t) {
    int i, top = *t;
    unsigned long c = 0;
    for (i = 0; i <= *t; i++) {
        unsigned long w = b[i], hi = w >> 30, s = (w << 2) + c;
        if (s < c)
            hi++;
        s += w;
        if (s < w)
            hi++;
        c = hi;
        b[i] = s;
    }
    if (c) {
        b[top + 1] = (unsigned long)c;
        top++;
    }
    *t = top;
}

static int sd_cmpbb(unsigned long *p, int tp, unsigned long *q, int tq) {
    int i;
    if (tp != tq)
        return tp > tq ? 1 : -1;
    for (i = tp; i >= 0; i--)
        if (p[i] != q[i])
            return p[i] > q[i] ? 1 : -1;
    return 0;
}

/* Compare the parsed value sdM*10^sd_e against c*2^r (c < 2^64): -1, 0, 1.
 * For e >= 0 sdA already holds sdM*5^e, so the value is sdA*2^e and the
 * comparison is sdA*2^(e-r) against c; for e < 0 (a = -e) the 5-power moves
 * to the small side: sdM against c*5^a*2^(r+a). */
static int sd_cp(unsigned long long c, long r) {
    int i, t, u;
    long s;
    if (sd_e >= 0) {
        s = sd_e - r;
        sdB[0] = (unsigned long)c;
        sdB[1] = (unsigned long)(c >> 32);
        t = c >> 32 ? 1 : 0;
        if (s < 0) { /* sdA against c*2^-s, both non-negative */
            sd_shl(sdB, &t, (int)-s);
            return sd_cmpbb(sdA, sd_topA, sdB, t);
        }
        if (s >= 64) /* sdA >= 1 puts sdA*2^s above 2^64, which is above c */
            return (sd_topA || sdA[0]) ? 1 : 0;
        i = s ? (c & ((1ULL << s) - 1)) != 0 : 0; /* the bits shifted out */
        c >>= s;
        if (sd_topA > 1)
            return 1;
        if (sdA[1] != (unsigned long)(c >> 32))
            return sdA[1] > (unsigned long)(c >> 32) ? 1 : -1;
        if (sdA[0] != (unsigned long)c)
            return sdA[0] > (unsigned long)c ? 1 : -1;
        return i ? -1 : 0; /* A == q with bits lost: A*2^s is below c */
    }
    sdB[0] = (unsigned long)c;
    sdB[1] = (unsigned long)(c >> 32);
    t = c >> 32 ? 1 : 0;
    for (i = 0; i < -sd_e; i++)
        sd_mul5(sdB, &t); /* the 5-power moves to the small side */
    s = r - sd_e;
    if (s >= 0) {
        if (s)
            sd_shl(sdB, &t, (int)s);
        return sd_cmpbb(sdM, sd_top, sdB, t);
    }
    for (i = 0; i <= sd_top; i++)
        sdA[i] = sdM[i];
    u = sd_top;
    sd_shl(sdA, &u, (int)(-s)); /* sdA = sdM << -s, against sdB * 2^s */
    return sd_cmpbb(sdA, u, sdB, t);
}

double strtod(const char *s, char **end) {
    const char *p = s, *pe;
    unsigned long long m = 0, c, bits = 0, d, half; /* bits 0 = underflow to zero */
    long long lo, hi, mid, k, r, E;
    int neg = 0, hex = 0, dot = 0, nd = 0, fd = 0, stk = 0;
    int e10 = 0, ee = 0, esign = 1, eok = 0, h, i, bl = 0, sft;
    int ns = 0, nz = 0, pad = 0, er = 0, drop = 0; /* digits seen, seen nonzero, extra hex digits, overflow, dropped integer digits */
    double dv;

    while (*p == ' ' || (*p >= '\t' && *p <= '\r'))
        p++; /* C99: leading whitespace */
    if (*p == '+' || *p == '-')
        neg = *p++ == '-';
    if ((p[0] | 32) == 'i' && (p[1] | 32) == 'n' && (p[2] | 32) == 'f') {
        p += 3;
        if ((p[0] | 32) == 'i' && (p[1] | 32) == 'n' && (p[2] | 32) == 'i' &&
            (p[3] | 32) == 't' && (p[4] | 32) == 'y')
            p += 5; /* "infinity" is one word */
        bits = ((unsigned long long)0x7ff << 52);
        goto done;
    }
    if ((p[0] | 32) == 'n' && (p[1] | 32) == 'a' && (p[2] | 32) == 'n') {
        p += 3;
        if (*p == '(') { /* the parenthesised sequence is consumed as a whole */
            for (p++; *p && *p != ')'; p++)
                ;
            if (*p)
                p++;
        }
        bits = ((unsigned long long)0x7ff8 << 48);
        goto done;
    }
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
        /* C99 7.20.1.3p4: "0x" with no hex digits is the decimal 0, so the
         * prefix is only taken when a hex digit follows (possibly after '.') */
        const char *t = p + 2;
        int hd = 0; /* a hex digit found (possibly after one '.') */
        for (;;) {
            if ((*t >= '0' && *t <= '9') || ((*t | 32) >= 'a' && (*t | 32) <= 'f')) {
                hd = 1;
                t++;
            } else if (*t == '.' && !hd)
                t++;
            else
                break;
        }
        if (hd) {
            hex = 1;
            p += 2;
        }
    }
    sdM[0] = 0; /* the loader does not zero BSS, and the words above it are
                 * written as sd_top grows */
    sd_top = 0;
    for (;; p++) { /* mantissa digits and the decimal point */
        int dg = *p;
        if (dg == '.' && !dot) {
            dot = 1;
            continue;
        }
        if (dg >= '0' && dg <= '9')
            d = (unsigned)(dg - '0');
        else if (hex && (dg | 32) >= 'a' && (dg | 32) <= 'f')
            d = (unsigned)(dg | 32) - 'a' + 10;
        else
            break;
        ns++;
        if (dot && (hex || !nz || nd < (hex ? 16 : SD_DIG)))
            fd++; /* a fractional position the kept digits stand for; a digit
                     dropped past the buffer is only a sticky bit, not a place */
        if (d)
            nz = 1;
        if (!nz)
            continue; /* leading zeros fill no digit slots: they only set the point */
        nd++;
        if (nd < (hex ? 16 : SD_DIG)) {
            if (hex)
                m = m * 16 + d;
            else { /* sdM = sdM * 10 + d, schoolbook with carry */
                unsigned long long r = d;
                for (i = 0; i <= sd_top; i++) {
                    r += (unsigned long long)sdM[i] * 10;
                    sdM[i] = (unsigned long)r;
                    r >>= 32;
                }
                if (r)
                    sdM[++sd_top] = (unsigned long)r;
            }
        } else if (hex) {
            if (d)
                stk = 1;
            pad++; /* each extra digit is a factor 16: it keeps the magnitude */
        } else {
            if (d)
                stk = 1; /* digits past the buffer only feed the sticky bit */
            if (!dot)
                drop++; /* before the point a dropped digit scales the mantissa */
        }
    }
    pe = p;
    if (hex ? (p[0] | 32) == 'p' : (p[0] | 32) == 'e') {
        p++;
        if (*p == '+' || *p == '-') {
            esign = *p == '-' ? -1 : 1;
            p++;
        }
        for (; *p >= '0' && *p <= '9'; p++) {
            if (ee < 100000)
                ee = ee * 10 + (*p - '0');
            eok = 1;
        }
        if (!eok) /* C99: a malformed exponent leaves its 'e' unconsumed */
            p = pe;
    }
    if (ns == 0) { /* no digits at all: no conversion, +0, endptr = s */
        if (end)
            *end = (char *)s;
        return 0.0;
    }
    if (hex) { /* the value is m * 16^pad * 2^f: power-of-two rounding */
        long long f = (long long)ee * esign - 4 * fd + 4 * pad;
        for (c = m; c; c >>= 1)
            bl++;
        E = bl - 1 + f; /* 2^E <= |x| < 2^(E+1) */
        if (m == 0) {
            bits = 0;
            goto done;
        }
        if (E >= 1024) {
            bits = ((unsigned long long)0x7ff << 52);
            er = 1;
            goto done;
        }
        if (E < -1022) { /* subnormal: the grid is 2^-1074 */
            long long sh = f + 1074;
            if (sh >= 0)
                k = m << sh; /* E < -1022 keeps k below 2^52, so this is exact */
            else if (sh <= -64)
                k = sh == -64 && m > (1ULL << 63); /* only past the midpoint */
            else {
                sft = (int)-sh;
                d = m & ((1ULL << sft) - 1);
                k = m >> sft;
                half = 1ULL << (sft - 1);
                if (d > half || (d == half && (stk || (k & 1))))
                    k++;
            }
            bits = k; /* k == 2^52 carries into the exponent field */
            goto done;
        }
        if (bl + 4 * pad <= 53) /* shift left in one go: bl + 4pad <= 53 here */
            k = m << (int)(53 - bl - 4 * pad); /* x * 2^(52-E), exact */
        else {
            sft = bl - 53;
            d = m & ((1ULL << sft) - 1);
            k = m >> sft;
            half = 1ULL << (sft - 1);
            if (d > half || (d == half && (stk || (k & 1))))
                k++;
        }
        if (k == (1ULL << 53)) { /* the rounding carried into the next binade */
            k = 1ULL << 52;
            E++;
        }
        if (E >= 1024) {
            bits = ((unsigned long long)0x7ff << 52);
            er = 1;
            goto done;
        }
        bits = ((unsigned long long)(E + 1023) << 52) | (k - (1ULL << 52));
        goto done;
    }
    e10 = ee * esign - fd + drop;
    if (e10 > 400)
        e10 = 400; /* past this 256 digits of M still round to inf/DBL_MAX */
    if (e10 < -580)
        e10 = -580; /* past this 256 digits of M still round to 0 */
    sd_e = e10;
    if ((sdM[0] | sd_top) == 0) {
        bits = 0;
        goto done;
    }
    if (e10 >= 0) { /* sdA = sdM * 5^e10: the value is sdA * 2^e10 */
        for (i = 0; i < SD_NW; i++) /* sdA holds anything above sd_top */
            sdA[i] = i <= sd_top ? sdM[i] : 0;
        sd_topA = sd_top;
        for (i = 0; i < e10; i++)
            sd_mul5(sdA, &sd_topA);
    }
    if (sd_cp(1, 1024) >= 0) { /* |x| >= 2^1024: rounds to inf */
        bits = ((unsigned long long)0x7ff << 52);
        er = 1;
        goto done;
    }
    if (sd_cp(1, -1075) < 0) /* below the smallest subnormal midpoint: 0 */
        goto done;           /* bits is still 0 */
    lo = -1075; /* the binade E with 2^E <= |x| < 2^(E+1): 11 bisections */
    hi = 1024;
    while (lo + 1 < hi) {
        mid = (lo + hi) >> 1; /* b32cc's 64-bit divide is not to be trusted here */
        if (sd_cp(1, mid) >= 0)
            lo = mid;
        else
            hi = mid;
    }
    E = (int)lo;
    lo = E < -1022 ? 0 : 1LL << 52; /* k = floor(|x| * 2^(52-E)): the grid is */
    hi = E < -1022 ? 1LL << 52 : 1LL << 53; /* 2^(E-52), subnormal 2^-1074 */
    r = E < -1022 ? -1074 : E - 52;
    while (lo + 1 < hi) {
        mid = (lo + hi) >> 1; /* b32cc's 64-bit divide is not to be trusted here */
        if (sd_cp((unsigned long long)mid, r) >= 0)
            lo = mid;
        else
            hi = mid;
    }
    k = lo;
    h = sd_cp(2 * k + 1, r - 1);
    if (h > 0 || (h == 0 && (stk || (k & 1))))
        k++;
    if (E >= -1022 && k == (1LL << 53)) { /* carry into the next binade; a */
        k = 1LL << 52;                   /* subnormal 2^52 is already DBL_MIN */
        E++;
    }
    if (E >= 1024) {
        bits = ((unsigned long long)0x7ff << 52);
        er = 1;
        goto done;
    }
    bits = E < -1022 ? (unsigned long long)k
                     : ((unsigned long long)(E + 1023) << 52) | (k - (1LL << 52));
done:
    if (end)
        *end = (char *)p;
    if (neg)
        bits |= ((unsigned long long)1 << 63);
    if (er || (nz && !((bits >> 52) & 0x7ff))) /* C99 7.20.1.3p10: ERANGE */
        errno = ERANGE;
    memcpy(&dv, &bits, 8);
    return dv;
}
#endif

/* qbe's -o/-I handling: the same short getopt as the reference toolchain's */
char *optarg;
int optind = 1, opterr = 1;
static char *next;

int getopt(int argc, char *const *argv, const char *opts)
{
    const char *p; char c;
    if (!next || !*next) {
        if (optind >= argc || argv[optind][0] != '-' || !argv[optind][1])
            return -1;
        next = argv[optind++] + 1;
    }
    c = *next++;
    for (p = opts; *p && *p != c; p++)
        ;
    if (!*p) return '?';
    if (p[1] == ':') {
        if (*next) optarg = next;
        else if (optind < argc) optarg = argv[optind++];
        else return '?';
        next = 0;
    }
    return c;
}

/* C99 7.20.1.3/.4 and 7.20.4.4. strtof and strtold go through the exact
 * strtod (long double is double here); _Exit skips the atexit handlers. */
/* C99 7.20.1.3p4: a value outside float's range gives HUGE_VALF and
 * ERANGE; a plain (float)strtod makes it inf with errno 0. Underflow to 0 or
 * a subnormal also sets ERANGE (glibc); NaN keeps errno as strtod left it. */
float strtof(const char *s, char **end) {
    double d = strtod(s, end);
    union { float f; unsigned long u; } fu;
    union { double d; unsigned long long u; } du; /* 64 bits: unsigned long is 32 here */
    du.d = d;
    fu.f = (float)d;
    /* only a finite value that rounds to infinity is
     * an overflow. An infinity spelled out in the input is a value (and a
     * finite input that overflowed the double already set ERANGE in strtod). */
    if ((fu.u & 0x7f800000UL) == 0x7f800000UL && (fu.u & 0x7fffffUL) == 0 &&
        (du.u & 0x7ff0000000000000UL) != 0x7ff0000000000000UL)
        errno = ERANGE; /* overflow: fu.f is +/-inf, i.e. HUGE_VALF */
    else if (d != 0 && (fu.u & 0x7f800000UL) == 0)
        errno = ERANGE; /* underflow to 0 or a subnormal */
    return fu.f;
}
long double strtold(const char *s, char **end) { return strtod(s, end); }
void _Exit(int status) { __b32_exit(status); }
