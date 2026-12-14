/* printf.c: formatted output.
 * One static function formats for all eight: C99 7.19.6.1, the lengths hh h l ll j z t, the conversions
 * d i o u x X c s p n %, glibc's output byte for byte. */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

/* The context the put callbacks keep: a stream (f not NULL) or a buffer of
 * n free bytes (f NULL); count runs on the bytes produced, also the ones a
 * full buffer refused. */
struct ctx {
    FILE *f;
    char *buf;
    size_t n;
    int count;
};

extern int __b32_paired;          /* stdio.c: 0 unchecked, 1 pairs, 2 single */
extern int __b32_uart_check(void);/* stdio.c: sets __b32_paired, returns it */
extern int __b32_putc(int);       /* the single-byte UART write (cc builtin) */
extern int __b32_stdredir;        /* stdio.c: 1 once stdout is redirected to a file */

static void put(int c, void *v) {
    struct ctx *s = (struct ctx *)v;
    if (s->f == stdout && !__b32_stdredir) { /* the hot path: as fputc's stdout branch */
        int p = __b32_paired;
        if (!p)
            p = __b32_uart_check();
        if (p == 1)
            __b32_putc(1);
        __b32_putc(c & 0xFF);
    } else if (s->f) {
        fputc(c, s->f);
    } else if (s->count < (int)s->n) {
        s->buf[s->count] = (char)c;
    }
    s->count++;
}

/* n times the byte c. */
static void run(int c, int n, void *v) {
    while (n-- > 0)
        put(c, v);
}

/* a whole string at once; the per-char fputc frames were the compile's output cost */
static void strout(const char *s, int n, void *v) {
    struct ctx *c = (struct ctx *)v;
    if (c->f)
        c->count += n, b32_wr_n(s, (size_t)n, c->f);
    else
        while (n-- > 0)
            put(*s++, v);
}

/* The digits of v in base, most significant first, into d (space for 24);
 * the count. 64-bit division for the ll and j lengths, 32 bits otherwise
 * (a value of the other lengths fits in 32 bits; its sign is done above). */
static int num_digits(unsigned long v, int base, char *d) {
    int i = 0;
    do {
        int r = (int)(v % (unsigned)base);
        d[i++] = (char)(r < 10 ? '0' + r : 'a' + r - 10);
        v /= (unsigned)base;
    } while (v);
    return i;
}

static int num_digits64(unsigned long long v, int base, char *d) {
    int i = 0;
    do {
        int r = (int)(v % (unsigned long)base);
        d[i++] = (char)(r < 10 ? '0' + r : 'a' + r - 10);
        v /= (unsigned long)base;
    } while (v);
    return i;
}

/* The integer conversion: the sign, the prefix, the digits (zeros in front
 * up to the precision), the padding. is64: the value's length was ll or j
 * (the other lengths fit in 32 bits, and take 32-bit division). */
static void conv_int(char conv, unsigned long long v, int is64,
                     int neg, int have_prec, int prec, int width, int fmin,
                     int fplus, int fsp, int fhash, int fzero, void *ctx) {
    static char d[24];
    int base = (conv == 'x' || conv == 'X') ? 16 : (conv == 'o' ? 8 : 10);
    int nd, orig;
    char c;
    int i, field, pad, zpad;
    nd = is64 ? num_digits64(v, base, d) : num_digits((unsigned long)v, base, d);
    orig = nd;
    /* # with o: an extra 0 in front, unless the value is 0 */
    if (fhash && conv == 'o' && v)
        nd++;
    if (have_prec && prec >= 0) {
        int nd0 = (prec == 0 && v == 0 && !(fhash && conv == 'o')) ? 0 : nd;
        nd = prec > nd0 ? prec : nd0;
    }
    field = nd + (neg || ((conv == 'd' || conv == 'i') && (fplus || fsp)));
    if (fhash && v && (conv == 'x' || conv == 'X'))
        field += 2;
    pad = width > field ? width - field : 0;
    zpad = (fzero && !fmin && !have_prec) ? pad : 0;
    if (!fmin)
        run(' ', pad - zpad, ctx);
    /* the sign; + and the space are only for the signed conversions */
    if (neg)
        put('-', ctx);
    else if ((conv == 'd' || conv == 'i') && fplus)
        put('+', ctx);
    else if ((conv == 'd' || conv == 'i') && fsp)
        put(' ', ctx);
    if (fhash && v && (conv == 'x' || conv == 'X')) {
        put('0', ctx);
        put(conv, ctx);
    }
    run('0', zpad, ctx);
    for (i = 0; i < nd; i++) {
        int idx = nd - 1 - i;
        c = idx < orig ? d[idx] : '0'; /* the precision's zeros */
        if (conv == 'X' && c >= 'a' && c <= 'f')
            c = (char)(c - 32);
        put(c, ctx);
    }
    if (fmin)
        run(' ', pad, ctx);
}
/* The exact decimal digits of the double d and its exponent (C99 7.19.6.1:
 * a conversion prints the exact value). m * 2^e is m * 2^e for e >= 0 and
 * m * 5^-e with the point -e places from the right for e < 0, so the digits
 * come off a bignum of 32-bit words: shift, or multiply by 5 as many times,
 * then divide. Static (no malloc): every value fits 96 words, 1200 digits. */
#define FP_NW 96
#define FP_DIGMAX 1200
static unsigned long fp_big[FP_NW];
static int fp_top;       /* index of the top nonzero word of fp_big */
static unsigned char fp_dig[FP_DIGMAX + 2];
static unsigned char fp_rev[FP_DIGMAX + 2];
static int fp_len;  /* digits in fp_dig, most significant first */
static int fp_pexp; /* the value is 0.fp_dig * 10^fp_pexp */
static int fp_neg;

/* big = x, x < 2^64. */
static void big_set(unsigned long long x) {
    int i;
    for (i = 0; i < FP_NW; i++)
        fp_big[i] = 0;
    fp_big[0] = (unsigned long)x;
    fp_big[1] = (unsigned long)(x >> 32);
    fp_top = x >> 32 ? 1 : 0;
}

/* big = x << n, x < 2^64, n >= 0. */
static void big_shl(unsigned long long x, int n) {
    int i;
    big_set(x);
    while (n > 0) {
        int k = n < 32 ? n : 32;
        unsigned long long carry = 0;
        unsigned long mask = (k == 32) ? 0UL : (~0UL >> (32 - k));
        for (i = 0; i < FP_NW; i++) {
            unsigned long w = fp_big[i];
            if (k == 32) { /* w << 32 is undefined for a 32-bit long */
                fp_big[i] = carry;
                carry = w;
            } else {
                unsigned long nc = (w >> (32 - k)) & mask;
                fp_big[i] = (w << k) | carry;
                carry = nc;
            }
        }
        n -= k;
    }
    fp_top = FP_NW - 1;
    while (fp_top > 0 && !fp_big[fp_top]) /* a 32-bit shift moves the top a whole word */
        fp_top--;
}

/* big *= 5. */
static void big_mul5(void) {
    int i, top = fp_top;
    unsigned long long t = 0;
    for (i = 0; i <= fp_top; i++) {
        unsigned long long r = t + (unsigned long long)fp_big[i] * 5;
        fp_big[i] = (unsigned long)r;
        t = r >> 32;
    }
    if (t) {
        fp_big[top + 1] = (unsigned long)t;
        top++;
    }
    fp_top = top;
}

/* The digits of big, most significant first, into fp_dig: the count. Divided
 * by 10^9 at a time from the least end (schoolroom; remainder under 10^9,
 * quotient under 2^32), least significant first, then reversed. */
static int big_digits(void) {
    static unsigned int chunk[FP_DIGMAX / 9 + 2];
    int nc = 0, i, j, n, top, nt;
    unsigned long r;
    top = fp_top;
    for (;;) {
        if (top < 0)
            break;
        r = 0; /* the carry starts each pass at 0 and leaves as the chunk */
        nt = -1;
        for (i = top; i >= 0; i--) { /* long division runs top-down */
            unsigned long long d = r * ((unsigned long long)1 << 32) + fp_big[i];
            unsigned long long q = 0;
            unsigned long long rr = 0;
            int b;
            for (b = 61; b >= 0; b--) { /* d / 10^9 by shifts: d < 2^62 */
                rr = rr * 2 + ((d >> b) & 1);
                if (rr >= 1000000000ULL) {
                    rr -= 1000000000ULL;
                    q |= 1ULL << b;
                }
            }
            r = (unsigned long)rr;
            fp_big[i] = (unsigned long)q;
            if (q && nt < 0)
                nt = i; /* the bound `top` must not move inside the loop */
        }
        chunk[nc++] = (unsigned int)r;
        top = nt; /* nt names a nonzero word, no trimming needed */
    }
    for (i = 0; i < nc; i++) {
        unsigned int v = chunk[i];
        for (j = 0; j < 9; j++) {
            fp_rev[i * 9 + j] = (unsigned char)('0' + v % 10);
            v /= 10;
        }
    }
    n = nc * 9;
    while (n > 1 && fp_rev[n - 1] == '0')
        n--;
    for (i = 0; i < n; i++)
        fp_dig[i] = fp_rev[n - 1 - i];
    return n;
}

/* The exact value of d: its digits into fp_dig, its exponent fp_pexp (the
 * value is 0.fp_dig * 10^fp_pexp) and its sign fp_neg. Returns 0 for an
 * infinity or a NaN, whose word glibc spells (fp_dig then holds it). */
static int fp_digits_raw(unsigned long long u) {
    unsigned long long m;
    int be, e2, i;
    be = (int)((u >> 52) & 0x7FF);
    fp_neg = (int)(u >> 63);
    if (be == 0x7FF) {
        fp_len = 3;
        if (u & ((1ULL << 52) - 1)) {
            fp_dig[0] = 'n';
            fp_dig[1] = 'a';
            fp_dig[2] = 'n';
        } else {
            fp_dig[0] = 'i';
            fp_dig[1] = 'n';
            fp_dig[2] = 'f';
        }
        fp_pexp = 0;
        return 0;
    }
    if ((u & ((1ULL << 63) - 1)) == 0) { /* a zero of either sign */
        fp_dig[0] = '0';
        fp_len = 1;
        fp_pexp = 0;
        return 1;
    }
    m = u & ((1ULL << 52) - 1);
    if (be)
        m |= 1ULL << 52;
    e2 = be ? be - 1075 : -1074; /* d = m * 2^e2 */
    if (e2 >= 0) {
        big_shl(m, e2); /* the integer m * 2^e2 */
        fp_len = big_digits();
        fp_pexp = fp_len;
    } else {
        big_set(m);
        for (i = 0; i < -e2; i++)
            big_mul5();
        fp_len = big_digits();
        fp_pexp = e2 + fp_len;
    }
    return 1;
}

/* Round the exact digits in fp_dig to nd significant digits, ties to even
 * (C99 7.19.6.1: the exact expansion decides; a tie keeps the even digit).
 * A carry grows the exponent and keeps one more digit. */
static void fp_round(int nd) {
    int i;
    if (fp_len > nd) {
        int up = 0;
        if (fp_dig[nd] > '5')
            up = 1;
        else if (fp_dig[nd] == '5') {
            for (i = nd + 1; i < fp_len; i++)
                if (fp_dig[i] != '0')
                    up = 1;
            if (!up && nd && (fp_dig[nd - 1] & 1)) /* the last kept digit is even */
                up = 1;
        }
        if (up) {
            for (i = nd - 1; i >= 0; i--) {
                if (fp_dig[i] != '9') {
                    fp_dig[i]++;
                    break;
                }
                fp_dig[i] = '0';
            }
            if (i < 0) { /* all nines carried: a 1 in front and a zero more */
                for (i = nd; i > 0; i--)
                    fp_dig[i] = fp_dig[i - 1];
                fp_dig[0] = '1';
                for (i = 1; i <= nd; i++)
                    fp_dig[i] = '0';
                nd++;
                fp_pexp++;
            }
        }
    }
    for (i = fp_len; i < nd; i++)
        fp_dig[i] = '0';
    fp_len = nd;
}

/* The exact digits of one double, computed once per line: a line formats
 * the same value a dozen times and the bignum work is the whole cost. */
static unsigned char fp_cdig[FP_DIGMAX + 2];
static unsigned long long fp_cbits;
static int fp_cok, fp_clen, fp_cpexp, fp_cneg, fp_cfin;

static int fp_digits(unsigned long long u) {
    int i, n;
    if (fp_cok && u == fp_cbits) {
        for (i = 0; i <= fp_clen; i++)
            fp_dig[i] = fp_cdig[i];
        fp_len = fp_clen;
        fp_pexp = fp_cpexp;
        fp_neg = fp_cneg;
        return fp_cfin;
    }
    n = fp_digits_raw(u);
    for (i = 0; i <= fp_len; i++)
        fp_cdig[i] = fp_dig[i];
    fp_cbits = u;
    fp_clen = fp_len;
    fp_cpexp = fp_pexp;
    fp_cneg = fp_neg;
    fp_cfin = n;
    fp_cok = 1;
    return n;
}

/* One of the six floating-point conversions: the value's exact digits
 * (fp_digits), rounded to as many of them as the conversion keeps, out to
 * the line with the sign, the point and the exponent. glibc's spellings:
 * inf and nan, at least two exponent digits, %.0f of .5 to the even 0,
 * %g's trailing zeros gone unless #. */
static void conv_fp(unsigned long long u, int conv, int upper, int have_prec, int prec,
                    int width, int fmin, int fplus, int fsp, int fhash,
                    int fzero, void *ctx) {
    char line[FP_DIGMAX + 64];
    int n = 0, i, p, nd, X, eform, zpad, pad;
    char sign = 0;
    int fin = fp_digits(u);
    if (!fin) { /* an infinity or a NaN: the sign and the word, no point */
        if (fp_neg)
            line[n++] = '-';
        else if (fplus)
            line[n++] = '+';
        else if (fsp)
            line[n++] = ' ';
        for (i = 0; i < fp_len; i++) { /* %E %F %G and %A spell the word in caps */
            char cw = (char)fp_dig[i];
            line[n++] = upper && cw >= 'a' ? (char)(cw - 32) : cw;
        }
        pad = width > n ? width - n : 0;
        if (!fmin)
            run(' ', pad, ctx);
        for (i = 0; i < n; i++)
            put(line[i], ctx);
        if (fmin)
            run(' ', pad, ctx);
        return;
    }
    if (fp_neg)
        sign = '-';
    else if (fplus)
        sign = '+';
    else if (fsp)
        sign = ' ';
    if (fp_len == 1 && fp_dig[0] == '0')
        X = 0; /* a zero's exponent is 0, not -1 (%e of 0.0) */
    else
        X = fp_pexp - 1;
    eform = 0; /* %e, %f and %g set it below; only they read it, never %a */
    if (conv == 'a') { /* the hex float, C99 7.19.6.1p8: 0x1.<hex>p<exp> */
        unsigned long long mant = u & ((1ULL << 52) - 1), m2;
        int be = (int)((u >> 52) & 0x7FF), b = 0, xd, i2, nh, dg1, st = 0;
        int hd[13];
        if (sign) /* the sign comes before the 0x (the branch fills the line from 0) */
            line[n++] = sign;
        if (fp_len == 1 && fp_dig[0] == '0') { /* a zero: no digits, exponent 0 */
            line[n++] = '0';
            line[n++] = 'x';
            line[n++] = '0';
            line[n++] = 'p';
            line[n++] = '+';
            line[n++] = '0';
        } else {
            if (!be && mant) /* a subnormal: the leading 1 is at its own bit */
                for (b = 51; b && !((mant >> b) & 1); b--)
                    ;
            xd = be ? be - 1023 : b - 1074;
            m2 = be ? mant << 10 : (mant << (51 - b)) << 10;
            for (i2 = 0; i2 < 13; i2++)
                hd[i2] = (int)((m2 >> (58 - 4 * i2)) & 15);
            if (have_prec && prec < 13) { /* round to prec hex digits, half-even */
                for (i2 = prec + 1; i2 < 13; i2++)
                    if (hd[i2])
                        st = 1;
                dg1 = hd[prec];
                if (dg1 > 8 || (dg1 == 8 && (st || (prec && hd[prec - 1] & 1)))) {
                    for (i2 = prec - 1; i2 >= 0; i2--) {
                        if (++hd[i2] < 16)
                            break;
                        hd[i2] = 0;
                    }
                    if (i2 < 0)
                        xd++; /* the fraction carried into the leading 1 */
                }
                nh = prec;
            } else
                for (nh = 13; nh && !hd[nh - 1]; nh--)
                    ; /* the exact digits, trailing zeros gone */
            line[n++] = '0';
            line[n++] = 'x';
            line[n++] = '1';
            if (nh || fhash) {
                line[n++] = '.';
                for (i2 = 0; i2 < nh; i2++) {
                    dg1 = hd[i2];
                    line[n++] = (char)(dg1 < 10
                                           ? '0' + dg1
                                           : (upper ? 'A' : 'a') + dg1 - 10);
                }
            }
            line[n++] = 'p';
            line[n++] = xd < 0 ? '-' : '+';
            {
                int ex = xd < 0 ? -xd : xd;
                char ed[8];
                int en = 0;
                do {
                    ed[en++] = (char)('0' + ex % 10);
                    ex /= 10;
                } while (ex);
                while (en)
                    line[n++] = ed[--en];
            }
        }
    } else if (conv == 'e') {
        nd = (have_prec ? prec : 6) + 1;
        if (nd < 1)
            nd = 1;
        fp_round(nd);
        X = fp_dig[0] == '0' ? 0 : fp_pexp - 1; /* fp_round may have carried it */
        eform = 1;
    } else if (conv == 'f') {
        nd = fp_pexp + (have_prec ? prec : 6);
        if (nd > FP_DIGMAX)
            nd = FP_DIGMAX;
        fp_round(nd); /* nd can be 0: then the value rounds to 1 or 0 */
        X = fp_pexp - 1; /* the carry can have raised it */
        eform = 0;
    } else { /* g */
        int P = have_prec ? (prec ? prec : 1) : 6;
        fp_round(P);
        X = fp_dig[0] == '0' ? 0 : fp_pexp - 1; /* fp_round may have carried it */
        nd = P;
        eform = (X < -4 || X >= P);
    }
    if (sign && conv != 'a')
        line[n++] = sign;
    if (conv == 'a')
        ; /* the hex float filled line already, sign and 0x prefix included */
    else if (eform) {
        line[n++] = (char)fp_dig[0];
        if (nd > 1 || fhash) {
            line[n++] = '.';
            for (i = 1; i < nd; i++)
                line[n++] = (char)fp_dig[i];
            if (conv == 'g' && !fhash) {
                while (n > 1 && line[n - 1] == '0')
                    n--;
                if (line[n - 1] == '.')
                    n--;
            }
        }
        line[n++] = upper ? 'E' : 'e';
        line[n++] = X < 0 ? '-' : '+';
        {
            int ex = X < 0 ? -X : X;
            char ed[12];
            int en = 0;
            do {
                ed[en++] = (char)('0' + ex % 10);
                ex /= 10;
            } while (ex);
            if (en < 2)
                ed[en++] = '0';
            while (en)
                line[n++] = ed[--en];
        }
    } else {
        int k = fp_pexp > 0 ? fp_pexp : 0; /* digits before the point */
        int fr = conv == 'g' ? (have_prec ? (prec ? prec : 1) : 6) - 1 - X
                             : (have_prec ? prec : 6);
        if (fr < 0)
            fr = 0;
        if (k == 0)
            line[n++] = '0';
        for (i = 0; i < k; i++)
            line[n++] = i < fp_len ? (char)fp_dig[i] : '0';
        if (fr > 0 || fhash) {
            line[n++] = '.';
            for (p = 1; p <= fr; p++) {
                int j = fp_pexp - 1 + p; /* the digit of weight 10^-p */
                line[n++] = (j >= 0 && j < fp_len) ? (char)fp_dig[j] : '0';
            }
            if (conv == 'g' && !fhash) {
                while (n > 1 && line[n - 1] == '0')
                    n--;
                if (line[n - 1] == '.')
                    n--;
            }
        }
    }
    pad = width > n ? width - n : 0;
    zpad = fzero && !fmin ? pad : 0;
    if (!fmin)
        run(' ', pad - zpad, ctx);
    { /* the sign, and 0x for %a, come before the zeros (7.19.6.1p6) */
        int head = 0;
        if (sign)
            head++;
        if (conv == 'a')
            head += 2;
        for (i = 0; i < head; i++)
            put(line[i], ctx);
        run('0', zpad, ctx);
        for (; i < n; i++)
            put(line[i], ctx);
    }
    if (fmin)
        run(' ', pad, ctx);
}
/* One formatting function for all eight: count the bytes it produced. */
static int format(const char *fmt, va_list ap, void *ctx) {
    for (;;) {
        const char *p = fmt;
        int fmin = 0, fplus = 0, fsp = 0, fhash = 0, fzero = 0;
        int width = 0, have_width = 0, prec = 0, have_prec = 0;
        int len = 0; /* 0 none, 1 h, 2 hh, 3 ll, 4 l, 5 j, 6 z, 7 t */
        int conv;
        if (*p != '%') {
            const char *q = p;
            if (!*p)
                break;
            while (q[1] && q[1] != '%')
                q++;
            strout(p, (int)(q - p + 1), ctx), fmt = q + 1;
            continue;
        }
        p++;
        for (; *p == '-' || *p == '+' || *p == ' ' || *p == '#' || *p == '0'; p++) {
            if (*p == '-')
                fmin = 1;
            else if (*p == '+')
                fplus = 1;
            else if (*p == ' ')
                fsp = 1;
            else if (*p == '#')
                fhash = 1;
            else
                fzero = 1;
        }
        if (*p == '*') {
            width = va_arg(ap, int);
            have_width = 1;
            p++;
            if (width < 0) {
                fmin = 1;
                width = -width;
            }
        } else {
            while (*p >= '0' && *p <= '9') {
                width = width * 10 + (*p - '0');
                have_width = 1;
                p++;
            }
        }
        if (*p == '.') {
            have_prec = 1;
            p++;
            if (*p == '*') {
                prec = va_arg(ap, int);
                p++;
                if (prec < 0)
                    have_prec = 0; /* as if there were none */
            } else {
                while (*p >= '0' && *p <= '9') {
                    prec = prec * 10 + (*p - '0');
                    p++;
                }
            }
        }
        if (*p == 'h' && p[1] == 'h') {
            len = 2;
            p += 2;
        } else if (*p == 'l' && p[1] == 'l') {
            len = 3;
            p += 2;
        } else if (*p == 'h') {
            len = 1;
            p++;
        } else if (*p == 'l') {
            len = 4;
            p++;
        } else if (*p == 'L') { /* long double has double's size and format here */
            len = 8;
            p++;
        } else if (*p == 'j') {
            len = 5;
            p++;
        } else if (*p == 'z') {
            len = 6;
            p++;
        } else if (*p == 't') {
            len = 7;
            p++;
        }
        conv = *p;
        fmt = p + 1;
        switch (conv) {
        case 'd':
        case 'i':
        case 'o':
        case 'u':
        case 'x':
        case 'X': {
            int neg = 0;
            long long sv;
            int signed_ = (conv == 'd' || conv == 'i');
            if (len == 2)
                sv = signed_ ? (signed char)va_arg(ap, int)
                             : (unsigned char)va_arg(ap, int);
            else if (len == 1)
                sv = signed_ ? (short)va_arg(ap, int)
                             : (unsigned short)va_arg(ap, int);
            else if (len == 3 || len == 5)
                sv = va_arg(ap, long long);
            else
                sv = va_arg(ap, int); /* none, l, j 32 bits, z, t */
            neg = signed_ && sv < 0;
            {
                unsigned long long uv = (unsigned long long)sv;
                unsigned long long v = neg ? -uv : uv;
                conv_int(conv, v, len == 3 || len == 5, neg, have_prec, prec,
                         width, fmin, fplus, fsp, fhash, fzero, ctx);
            }
            break;
        }
        case 'a':
        case 'A':
        case 'e':
        case 'E':
        case 'f':
        case 'F':
        case 'g':
        case 'G':
            conv_fp(va_arg(ap, unsigned long long), conv | 32, conv < 'a' ? 1 : 0,
                    have_prec, prec, width, fmin, fplus, fsp, fhash, fzero, ctx);
            break;
        case 'c': {
            int c = (unsigned char)va_arg(ap, int);
            int pad = width > 1 ? width - 1 : 0;
            if (!fmin)
                run(' ', pad, ctx);
            put(c, ctx);
            if (fmin)
                run(' ', pad, ctx);
            break;
        }
        case 's': {
            const char *s = va_arg(ap, const char *);
            int sl = 0, pad;
            while (s[sl])
                sl++;
            if (have_prec && prec >= 0 && prec < sl)
                sl = prec;
            pad = have_width && width > sl ? width - sl : 0;
            if (!fmin)
                run(' ', pad, ctx);
            strout(s, sl, ctx);
            if (fmin)
                run(' ', pad, ctx);
            break;
        }
        case 'p': {
            void *a = va_arg(ap, void *);
            static char d[12];
            unsigned long v = (unsigned long)(size_t)a;
            int nd = a ? num_digits(v, 16, d) : 0;
            int alen = a ? 2 + nd : 5; /* (nil) */
            int i, pad;
            pad = width > alen ? width - alen : 0;
            if (!fmin)
                run(' ', pad, ctx);
            if (!a) {
                static const char nil[] = "(nil)";
                for (i = 0; nil[i]; i++)
                    put(nil[i], ctx);
            } else {
                put('0', ctx);
                put('x', ctx);
                for (i = 0; i < nd; i++)
                    put(d[nd - 1 - i], ctx);
            }
            if (fmin)
                run(' ', pad, ctx);
            break;
        }
        case 'n': {
            struct ctx *s = (struct ctx *)ctx;
            int c = s->count;
            switch (len) {
            case 2: {
                signed char *q = va_arg(ap, signed char *);
                *q = (signed char)c;
                break;
            }
            case 1: {
                short *q = va_arg(ap, short *);
                *q = (short)c;
                break;
            }
            case 3:
            case 5: {
                long long *q = va_arg(ap, long long *);
                *q = (long long)c;
                break;
            }
            default: {
                int *q = va_arg(ap, int *);
                *q = c;
            }
            }
            break;
        }
        case '%':
            put('%', ctx);
            break;
        default:
            put('%', ctx);
            put(conv, ctx);
            break;
        }
    }
    return ((struct ctx *)ctx)->count;
}

static int stream(const char *fmt, FILE *f, va_list ap) {
    struct ctx c;
    c.f = f;
    c.buf = NULL;
    c.n = 0;
    c.count = 0;
    return format(fmt, ap, &c);
}

static int buffer(char *buf, size_t n, const char *fmt, va_list ap) {
    struct ctx c;
    c.f = NULL;
    c.buf = buf;
    c.n = n > 0 ? n - 1 : 0;
    c.count = 0;
    {
        int r = format(fmt, ap, &c);
        if (n > 0)
            buf[c.count < (int)n ? c.count : (int)n - 1] = '\0';
        return r;
    }
}

int printf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = stream(fmt, stdout, ap);
    va_end(ap);
    return r;
}

int fprintf(FILE *f, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = stream(fmt, f, ap);
    va_end(ap);
    return r;
}

int sprintf(char *buf, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = buffer(buf, (size_t)2147483647, fmt, ap);
    va_end(ap);
    return r;
}

int snprintf(char *buf, size_t n, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = buffer(buf, n, fmt, ap);
    va_end(ap);
    return r;
}

int vprintf(const char *fmt, __builtin_va_list ap) {
    return stream(fmt, stdout, ap);
}

int vfprintf(FILE *f, const char *fmt, __builtin_va_list ap) {
    return stream(fmt, f, ap);
}

int vsprintf(char *buf, const char *fmt, __builtin_va_list ap) {
    return buffer(buf, (size_t)2147483647, fmt, ap);
}

int vsnprintf(char *buf, size_t n, const char *fmt, __builtin_va_list ap) {
    return buffer(buf, n, fmt, ap);
}
