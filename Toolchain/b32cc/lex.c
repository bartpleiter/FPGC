/* lex.c: the lexer of b32cc. */
#include "b32cc.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

/* the unit's spliced texts (see b32cc.h); a chain, because lex() runs
 * again for every #included file. */
struct LexText { char *s; struct LexText *next; };
static struct LexText *lex_texts;

void lex_text_free(void) {
    while (lex_texts) {
        struct LexText *n = lex_texts->next;
        free(lex_texts->s);
        free(lex_texts);
        lex_texts = n;
    }
}

/* The 37 keywords of C99. */
static const char *KEYWORDS[] = {
    "auto",   "break",   "case",   "char",     "const",  "continue", "default", "do",
    "double", "else",    "enum",   "extern",   "float",  "for",      "goto",    "if",
    "inline", "int",     "long",   "register", "restrict", "return", "short",   "signed",
    "sizeof", "static",  "struct", "switch",   "typedef", "union",  "unsigned", "void",
    "volatile", "while", "_Bool",  "_Complex", "_Imaginary",
};

#define KWHS 512
static int kwtab[KWHS]; /* keyword index + 1, 0 when the slot is free */
static int kw_ready;

static int kw_lookup(const char *s, int n) {
    if (!kw_ready) {
        kw_ready = 1;
        for (int k = 0; k < (int)(sizeof KEYWORDS / sizeof KEYWORDS[0]); k++) {
            const char *w = KEYWORDS[k];
            unsigned h = fnv_hash(w, (int)strlen(w)) & (KWHS - 1);
            while (kwtab[h])
                h = (h + 1) & (KWHS - 1);
            kwtab[h] = k + 1;
        }
    }
    unsigned h = fnv_hash(s, n) & (KWHS - 1);
    while (kwtab[h]) {
        const char *w = KEYWORDS[kwtab[h] - 1];
        int m = 0; /* strlen and memcmp as calls cost more than the scan */
        while (m < n && w[m] == s[m])
            m++;
        if (m == n && w[m] == '\0')
            return 1;
        h = (h + 1) & (KWHS - 1);
    }
    return 0;
}

/* the classes are a table built once (one load beats six compares); CK_IC covers ident starts. */
#define CK_WS 1 /* blank */
#define CK_IS 2 /* ident start */
#define CK_IC 4 /* ident char (ident starts and digits) */
static unsigned char cls[256];
static void cls_init(void) {
    for (int c = 0; c < 256; c++) {
        int id = c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        cls[c] = (id ? CK_IS : 0) | (id || (c >= '0' && c <= '9') ? CK_IC : 0)
               | (c == ' ' || c == 9 || c == 11 || c == 12 || c == 13 ? CK_WS : 0);
    }
}
#define is_ident_start(c) (cls[(unsigned char)(c)] & CK_IS)
#define is_ident_char(c) (cls[(unsigned char)(c)] & CK_IC)
#define is_digit(c) ((c) >= '0' && (c) <= '9')
static int is_hex_digit(char c) { return is_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
static int is_oct_digit(char c) { return c >= '0' && c <= '7'; }
static int hex_val(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    return c - 'A' + 10;
}

/* A lexing error at line:col: the file:line:col: error: line to stderr, exit 1. */
static void lex_error(const char *path, int line, int col, const char *fmt, ...) {
    fprintf(stderr, "%s:%d:%d: error: ", path, line, col);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    exit(1);
}

/* The optional number suffix: [uU] with an optional l/L/ll/LL, or one of those with an
 * optional [uU]. Advances i past it (a no-op when there is none). */
static void number_suffix(const char *src, size_t *pi) {
    const char *p = src + *pi;
    int ll;
    if (p[0] == 'u' || p[0] == 'U') {
        p++;
        ll = (p[0] == 'l' && p[1] == 'l') || (p[0] == 'L' && p[1] == 'L');
        if (ll)
            p += 2;
        else if (p[0] == 'l' || p[0] == 'L')
            p++;
    } else if (p[0] == 'l' || p[0] == 'L') {
        ll = (p[0] == 'l' && p[1] == 'l') || (p[0] == 'L' && p[1] == 'L');
        if (ll)
            p += 2;
        else
            p++;
        if (p[0] == 'u' || p[0] == 'U')
            p++;
    }
    *pi = (size_t)(p - src);
}

static char *str_grow(char *buf, size_t *cap, size_t need); /* defined below */

/* round a literal's digits to float directly (C99 5.2.4.2.2, as gcc's
 * strtof does). (float)(double) rounds twice: lit_double_round's first literal
 * is 1e-23 above the float midpoint 1+2^-24, far below a double's ulp there.
 * The digits become an unsigned integer N (32-bit limbs); the value is
 * N * base^E, rounded to 24 significand bits, ties-to-even. The sign is a
 * separate token, so the result is unsigned. */
typedef struct { uint32_t *v; int n, cap; } Big;

static void big_grow(Big *b, int need) {
    if (need <= b->cap)
        return;
    while (b->cap < need)
        b->cap = b->cap ? b->cap * 2 : 8;
    b->v = realloc(b->v, (size_t)b->cap * 4);
    if (!b->v)
        fatal("out of memory");
}

static Big big_copy(const Big *a) {
    Big b = {0};
    big_grow(&b, a->n + 1);
    memcpy(b.v, a->v, (size_t)a->n * 4);
    b.n = a->n;
    return b;
}

static void big_digit(Big *b, int d, int base) { /* b = b*base + d */
    big_grow(b, b->n + 1);
    uint64_t carry = (uint64_t)d;
    for (int i = 0; i < b->n; i++) {
        uint64_t t = (uint64_t)b->v[i] * base + carry;
        b->v[i] = (uint32_t)t;
        carry = t >> 32;
    }
    if (carry)
        b->v[b->n++] = (uint32_t)carry;
}

static int big_bitlen(const Big *b) {
    for (int i = b->n - 1; i >= 0; i--)
        if (b->v[i]) {
            int k = 1; /* no __builtin_clz; self-compile runs b32cc here */
            for (uint32_t v = b->v[i] >> 1; v; v >>= 1)
                k++;
            return i * 32 + k;
        }
    return 0;
}

static void big_shl(Big *b, int k) { /* b <<= k, in place */
    int w = k / 32, r = k % 32;
    if (w) {
        big_grow(b, b->n + w);
        memmove(b->v + w, b->v, (size_t)b->n * 4);
        memset(b->v, 0, (size_t)w * 4);
        b->n += w;
    }
    if (r) {
        big_grow(b, b->n + 1);
        uint64_t carry = 0;
        for (int i = 0; i < b->n; i++) {
            uint64_t t = ((uint64_t)b->v[i] << r) | carry;
            carry = (uint64_t)b->v[i] >> (32 - r);
            b->v[i] = (uint32_t)t;
        }
        if (carry)
            b->v[b->n++] = (uint32_t)carry;
    }
}

static int big_cmp(const Big *a, const Big *b) { /* -1, 0, 1; zero limbs may lead */
    int an = a->n, bn = b->n;
    while (an > 0 && !a->v[an - 1])
        an--;
    while (bn > 0 && !b->v[bn - 1])
        bn--;
    if (an != bn)
        return an < bn ? -1 : 1;
    for (int i = an - 1; i >= 0; i--)
        if (a->v[i] != b->v[i])
            return a->v[i] < b->v[i] ? -1 : 1;
    return 0;
}

/* q = n / d, r = n % d by shift and subtract; d > 0; q and r are cleared
 * and grown here (they keep their storage afterwards). */
static void big_divmod(const Big *n, const Big *d, Big *q, Big *r) {
    int bits = big_bitlen(n);
    big_grow(q, bits / 32 + 2);
    big_grow(r, d->n + 2);
    memset(q->v, 0, (size_t)q->cap * 4);
    memset(r->v, 0, (size_t)r->cap * 4);
    q->n = r->n = 0;
    for (int i = bits - 1; i >= 0; i--) {
        uint64_t carry = ((uint64_t)n->v[i >> 5] >> (i & 31)) & 1; /* r = r*2 + n_i */
        for (int j = 0; j < r->n; j++) {
            uint64_t t = ((uint64_t)r->v[j] << 1) | carry;
            r->v[j] = (uint32_t)t;
            carry = t >> 32;
        }
        if (carry)
            r->v[r->n++] = (uint32_t)carry;
        if (big_cmp(r, d) >= 0) { /* r -= d */
            uint64_t borrow = 0;
            for (int j = 0; j < r->n; j++) {
                uint64_t t = r->v[j], sub = (j < d->n ? d->v[j] : 0) + borrow;
                borrow = t < sub;
                r->v[j] = (uint32_t)(t - sub);
            }
            while (r->n > 0 && !r->v[r->n - 1])
                r->n--;
            q->v[i >> 5] |= 1u << (i & 31);
        }
    }
    q->n = (bits + 31) / 32;
}

static uint32_t float_bits(const char *s) {
    int i = 0, hex = s[0] == '0' && (s[1] == 'x' || s[1] == 'X');
    int base = hex ? 16 : 10;
    if (hex)
        i = 2;
    Big N = {0};
    long e = 0, D = 0; /* the exponent, and the count of dropped digits */
    int frac = 0, dot = 0, tail = 0, kept = 0, started = 0;
    for (; s[i]; i++) {
        char c = s[i];
        if (c == '.') {
            dot = 1;
            continue;
        }
        if (hex ? c == 'p' || c == 'P' : c == 'e' || c == 'E') {
            long ev = 0;
            int neg = 0;
            i++;
            if (s[i] == '+' || s[i] == '-')
                neg = s[i++] == '-';
            for (int k = 0; is_digit(s[i]) && k < 9; k++, i++)
                ev = ev * 10 + s[i] - '0';
            for (; is_digit(s[i]); i++)
                ;
            e = neg ? -ev : ev;
            if (e > 99999)
                e = 99999;
            else if (e < -99999)
                e = -99999;
            break;
        }
        int d = is_digit(c) ? c - '0' : hex ? hex_val(c) : -1;
        if (d < 0)
            break;
        if (dot)
            frac++;
        if (!d && !started) /* 000...0001.5 - leading zeros are not kept */
            continue;
        started = 1;
        if (kept < 40) {
            big_digit(&N, d, base);
            kept++;
        } else {
            D++;
            if (d)
                tail = 1;
        }
    }
    /* value = N * mb^E: a hex exponent counts powers of two, D restores dropped digits */
    long E = hex ? e - 4 * frac + 4 * D : e - frac + D;
    int mb = hex ? 2 : 10;
    if (!N.n)
        return 0;
    /* log2 of the value, within 1 bit; the clamps keep the work below to a
     * few hundred bits and never fire inside (or near) the float range. */
    double lg = big_bitlen(&N) + E * (hex ? 1.0 : 3.321928094887362);
    if (lg > 140)
        return 0x7F800000; /* above 2^139: no float reaches it, inf */
    if (lg < -160)
        return 0; /* below 2^-159: under half the smallest subnormal, 0 */
    int k; /* value = (q + rem/den) * 2^(k-23), q in [2^23, 2^24) */
    Big q = {0}, rem = {0}, den = {0};
    if (E >= 0) {
        Big W = big_copy(&N);
        for (long j = 0; j < E; j++)
            big_digit(&W, 0, mb);
        k = big_bitlen(&W) - 1;
        int s2 = k - 23;
        q = big_copy(&W);
        if (s2 > 0) {
            big_grow(&den, 1);
            den.v[0] = 1;
            den.n = 1;
            big_shl(&den, s2); /* den = 2^s2; q, rem = W / den */
            Big w = big_copy(&W);
            big_divmod(&w, &den, &q, &rem);
        } else if (s2 < 0)
            big_shl(&q, -s2);
    } else {
        long m = -E;
        big_grow(&den, 1);
        den.v[0] = 1;
        den.n = 1;
        for (long j = 0; j < m; j++)
            big_digit(&den, 0, mb); /* den = mb^m */
        Big t = big_copy(&N);
        big_shl(&t, 126);
        Big q0 = {0};
        big_divmod(&t, &den, &q0, &rem); /* q0 = floor(value * 2^126) */
        if (!big_bitlen(&q0)) { /* value < 2^-126: subnormal or 0; round to 2^-149 */
            Big t2 = big_copy(&N);
            big_shl(&t2, 149);
            Big qs = {0}, rs = {0};
            big_divmod(&t2, &den, &qs, &rs);
            uint64_t qv2 = qs.n ? qs.v[0] : 0;
            int up2 = 0, tie2 = 0;
            if (big_bitlen(&rs) > 0) {
                Big u = big_copy(&rs);
                big_shl(&u, 1);
                int c = big_cmp(&u, &den);
                up2 = c > 0;
                tie2 = c == 0;
            }
            if (up2 || (tie2 && (tail || (qv2 & 1))))
                qv2++;
            if (qv2 == (1ull << 23))
                return 1 << 23; /* rounds up to the smallest normal */
            return (uint32_t)qv2;
        }
        k = big_bitlen(&q0) - 127; /* 2^k <= value < 2^(k+1), k >= -126 */
        int sh = 23 - k;
        Big num = big_copy(&N);
        if (sh >= 0)
            big_shl(&num, sh);
        else
            big_shl(&den, -sh); /* den is the fraction's denominator now */
        big_divmod(&num, &den, &q, &rem);
    }
    /* Round to nearest, ties to even; rem/den is the exact leftover. Dropped
     * decimal digits (tail) are far below half a float ulp, so they only
     * turn an exact tie into an upward push. */
    uint64_t qv = q.n > 0 ? q.v[0] : 0;
    if (q.n > 1)
        qv |= (uint64_t)q.v[1] << 32;
    int up = 0, tie = 0;
    if (big_bitlen(&rem) > 0) {
        Big t = big_copy(&rem);
        big_shl(&t, 1); /* compare 2*rem with the denominator den */
        int c = big_cmp(&t, &den);
        up = c > 0;
        tie = c == 0;
    }
    if (up || (tie && (tail || (qv & 1))))
        qv++;
    if (qv == (1ull << 24)) {
        qv >>= 1;
        k++;
    }
    int be = k + 127; /* biased exponent; qv holds the 24-bit significand */
    if (be >= 255)
        return 0x7F800000; /* overflow: inf */
    return (uint32_t)be << 23 | (uint32_t)(qv & 0x7FFFFF);
}

static void lex_float(const char *text, size_t *pi, size_t s, Token *t, const char *path, int line, int col) {
    /* 6.4.4.2 puts no limit on the digits; the buffer grows (000...0001.5) */
    size_t n = *pi - s, cap = n + 64;
    char *buf = xmalloc(cap);
    memcpy(buf, text + s, n); /* the "0x" and the digits scanned already */
    size_t i = *pi;
    /* a-f are fraction digits only in a hex float (1.5abc stops at the 'a') */
    int hex = n >= 2 && (buf[1] == 'x' || buf[1] == 'X');
    for (;;) {
        char c = text[i];
        /* 'f'/'F' is a suffix, not a fraction digit, unless another float
         * character follows (0x.ffffp0 keeps its fraction). */
        if ((c == 'f' || c == 'F') && !is_hex_digit(text[i + 1])
            && text[i + 1] != '.' && text[i + 1] != 'p' && text[i + 1] != 'P'
            && text[i + 1] != 'e' && text[i + 1] != 'E')
            break;
        if (!((hex && is_hex_digit(c)) || (!hex && is_digit(c)) || c == '.'
                || c == 'p' || c == 'P' || c == 'e' || c == 'E'))
            break;
        buf = str_grow(buf, &cap, n + 3);
        buf[n++] = c;
        if ((c == 'p' || c == 'P' || c == 'e' || c == 'E') && (text[i + 1] == '+' || text[i + 1] == '-'))
            buf[n++] = text[++i];
        i++;
    }
    buf[n] = 0;
    /* 6.4.4.2 - the pp-number's float form is checked: one '.', one exponent
     * with digits; a hex float has its 'p' (0x1p, 1e+ and 0x1.8 are not floats) */
    {
        int dots = 0, expc = 0, bad = 0;
        for (char *q = buf; *q && !bad; q++) {
            if (*q == '.') {
                if (++dots > 1)
                    bad = 1; /* 1.2.3 */
                continue;
            }
            int isexp = 0;
            if (hex)
                isexp = (*q == 'p' || *q == 'P');
            else if (*q == 'p' || *q == 'P')
                bad = 1; /* 'p' is no float character in a decimal constant */
            else if (*q == 'e' || *q == 'E')
                isexp = 1;
            if (!isexp)
                continue;
            if (expc)
                bad = 1; /* two exponents (1e5e5) */
            expc = 1;
            char *r = q + 1;
            if (*r == '+' || *r == '-')
                r++;
            if (*r < '0' || *r > '9')
                bad = 1; /* the exponent has no digits */
        }
        if (hex && !expc)
            bad = 1; /* a hex float without its p exponent (0x1.8) */
        if (bad)
            /* 6.4.8 - the pp-number is a valid
             * preprocessing token wherever it is only text (a skipped group, #error,
             * # and ##); the error is at its use as a constant (6.4.4), as for the
             * integer suffixes. */
            t->badnum = 1;
    }
    char *end;
    double dv;
    if (text[i] == 'f' || text[i] == 'F') {
        /* an f literal rounds its digits to float directly, not via
         * double (see float_bits); the float's value goes in val as a double. */
        uint32_t fb = float_bits(buf);
        float f;
        memcpy(&f, &fb, 4);
        dv = (double)f;
    } else
        dv = strtod(buf, &end); /* its bits go in val, off the token */
    if (!(text[i] == 'f' || text[i] == 'F') && end == buf)
        lex_error(path, line, col, "invalid floating constant");
    memcpy(&t->val, &dv, 8);
    t->is_float = 1;
    free(buf);
    if (text[i] == 'f' || text[i] == 'F') { t->is_float = 2; i++; }
    else if (text[i] == 'l' || text[i] == 'L') { t->is_float = 3; i++; } /* long double constant, double's bits */
    else if (is_ident_char(text[i]))
        t->badnum = 1; /* 1.5abc is a pp-number, not a float; the error is at
                          its use, so a paste stays legal */
    *pi = i;
}

/* a number's tail: '.' - and 'p'/'P' (fp 1, hex) or 'e'/'E' (fp 2) - makes it a float; else an integer suffix. */
static void num_tail(const char *text, size_t *pi, size_t s, Token *t, int fp,
    const char *path, int line, int col) {
    char c = text[*pi];
    if (c == '.' || (fp == 1 && (c == 'p' || c == 'P')) ||
        (fp == 2 && (c == 'e' || c == 'E')))
        lex_float(text, pi, s, t, path, line, col);
    else {
        number_suffix(text, pi);
        if (is_ident_char(text[*pi])) /* letters after a whole number are not
            part of a suffix (C99 6.4.4.1, 6.4.8: 1LLL, 1u8, 10abc, 0x1fz); the token is
            a pp-number and the error is at its use: cat(0x,1F) pastes to 0x1F */
            t->badnum = 1;
        while (is_ident_char(text[*pi]))
            (*pi)++; /* 6.4.8 - a digit followed by letters is a pp-number (cat(0x,1F)) */
    }
}

/* an invalid escape is deferred like an unterminated literal: the token is
 * emitted with badesc set and the preprocessor reports it only where the token survives,
 * so a stray quote or backslash in a skipped #if 0 group is fine (pp_skip_backslash). */
static int esc_bad;

/* The value of the escape at p (a backslash); returns the position past it. */
/* ub/ubl (may be NULL) receive the UTF-8 of a \u or \U escape's code point,
 * and *ubl is 0 for every other escape. */
static const char *escape_value(const char *p, uint32_t *val, const char *path, int line, int col, int wide,
    char *ub, int *ubl) {
    char e = p[1];
    uint32_t v;
    if (ubl)
        *ubl = 0;
    switch (e) {
    case 'n': v = 10; p += 2; break;
    case 't': v = 9; p += 2; break;
    case 'r': v = 13; p += 2; break;
    case '\\': v = 92; p += 2; break; /* no case '0' here; \012 is three octal digits */
    case 'u': case 'U': { /* 6.4.4.4 universal character names, 4 or 8 hex digits */
        int k = e == 'u' ? 4 : 8;
        v = 0;
        for (int j = 0; j < k; j++) {
            char h = p[2 + j];
            if (!is_hex_digit(h))
                lex_error(path, line, col, "malformed universal character name");
            v = v * 16u + (uint32_t)hex_val(h);
        }
        p += 2 + k;
        if (ub) {
            uint32_t cp = v;
            if (cp < 0x80) {
                *ub++ = (char)cp;
                *ubl = 1;
            } else if (cp < 0x800) {
                *ub++ = (char)(0xC0u | cp >> 6);
                *ub++ = (char)(0x80u | (cp & 0x3F));
                *ubl = 2;
            } else if (cp < 0x10000) {
                *ub++ = (char)(0xE0u | cp >> 12);
                *ub++ = (char)(0x80u | ((cp >> 6) & 0x3F));
                *ub++ = (char)(0x80u | (cp & 0x3F));
                *ubl = 3;
            } else {
                *ub++ = (char)(0xF0u | cp >> 18);
                *ub++ = (char)(0x80u | ((cp >> 12) & 0x3F));
                *ub++ = (char)(0x80u | ((cp >> 6) & 0x3F));
                *ub++ = (char)(0x80u | (cp & 0x3F));
                *ubl = 4;
            }
        }
        break;
    }
    case '\'': v = 39; p += 2; break;
    case '"': v = 34; p += 2; break;
    case 'a': v = 7; p += 2; break;
    case 'b': v = 8; p += 2; break;
    case 'f': v = 12; p += 2; break;
    case 'v': v = 11; p += 2; break;
    case '?': v = 63; p += 2; break;
    case 'x':
        p += 2;
        if (!is_hex_digit(p[0]))
            esc_bad = 1; /* deferred, as for the default case below */
        v = 0;
        while (is_hex_digit(p[0])) {
            uint32_t d = (uint32_t)hex_val(p[0]);
            if (wide && v > (0xFFFFFFFFu - d) / 16u)
                lex_error(path, line, col, "value too large for a wide literal");
            v = v * 16u + d;
            p++;
        }
        if (!wide)
            v &= 0xFF;
        break;
    default:
        if (!is_oct_digit(e))
            esc_bad = 1; /* deferred to the preprocessor (see above) */
        v = 0;
        p += 1;
        for (int n = 0; n < 3 && is_oct_digit(p[0]); n++) {
            v = v * 8 + (p[0] - '0');
            p++;
        }
        if (!wide)
            v &= 0xFF;
        break;
    }
    *val = v;
    return p;
}

/* Grow buf to at least need bytes. */
static char *str_grow(char *buf, size_t *cap, size_t need) {
    if (need <= *cap)
        return buf;
    size_t c = *cap;
    while (c < need)
        c *= 2;
    char *p = realloc(buf, c);
    if (!p)
        fatal("out of memory");
    *cap = c;
    return p;
}

/* Grow buf to at least need elements (wide literals). */
static uint32_t *wstr_grow(uint32_t *buf, size_t *cap, size_t need) {
    if (need <= *cap)
        return buf;
    size_t c = *cap;
    while (c < need)
        c *= 2;
    uint32_t *p = realloc(buf, c * sizeof *p);
    if (!p)
        fatal("out of memory");
    *cap = c;
    return p;
}

/* The length of the punctuator at q (no digraphs; # and ## included). The first character
 * picks the set to check, so one token costs a few comparisons, not a scan of the table.
 * Any character not in the table is the single-character token the lexer makes of it. */
static size_t punct_len(char c, char c1, char c2) {
    switch (c) {
    case '.': return (c1 == '.' && c2 == '.') ? 3 : 1;
    case '<': return c1 == '<' ? ((c2 == '=') ? 3 : 2) : ((c1 == '=') ? 2 : 1);
    case '>': return c1 == '>' ? ((c2 == '=') ? 3 : 2) : ((c1 == '=') ? 2 : 1);
    case '-': return (c1 == '>' || c1 == '-' || c1 == '=') ? 2 : 1;
    case '+': return (c1 == '+' || c1 == '=') ? 2 : 1;
    case '*': case '/': case '%': case '!': case '^': case '=':
        return c1 == '=' ? 2 : 1;
    case '&': return (c1 == '=' || c1 == '&') ? 2 : 1;
    case '|': return (c1 == '=' || c1 == '|') ? 2 : 1;
    case '#': return c1 == '#' ? 2 : 1;
    default: return 1;
    }
}

/* Translation phase 2: the text without its backslash-newlines, and for each byte (and the end) the
 * line and column of that byte in src. The backslash and the newline are both removed. */
static char *phase2(const char *src, size_t *plen, int **pline, int **pstart) {
    size_t n = strlen(src);
    /* splices are rare; scan first, and copy the text in one go when none */
    int spliced = 0;
    /* backslash-CR-LF is a splice too, and CR-LF ends lines (gcc does both) */
    for (size_t i = 0; i < n; i++)
        if ((src[i] == '\\' && (src[i + 1] == '\n' || (src[i + 1] == '\r' && src[i + 2] == '\n')))
            || (src[i] == '\r' && src[i + 1] == '\n')) { spliced = 1; break; }
    if (!spliced) {
        char *t = xmalloc(n + 8); /* only the 8 slack bytes need zeroing */
        memcpy(t, src, n), memset(t + n, 0, 8);
        *plen = n, *pline = NULL, *pstart = NULL;
        return t;
    }
    char *text = xcalloc(n + 8, 1); /* 7 bytes of slack: tests read text[i+1] .. text[i+3] past the end */
    int *line = xcalloc(n + 2, sizeof *line);
    /* start[ln] is where the physical line ln begins in text; a column is
     * i - start[line[i]] + 1 at use, so no per-byte column array at all */
    int *start = xcalloc(n + 2, sizeof *start);
    size_t k = 0;
    int ln = 1;
    for (size_t i = 0; i < n; i++) {
        if (src[i] == '\\' && src[i + 1] == '\n') {
            i++;
            ln++;
            start[ln] = (int)k;
            continue;
        }
        if (src[i] == '\\' && src[i + 1] == '\r' && src[i + 2] == '\n') {
            i += 2; /* splice over backslash, CR and LF */
            ln++;
            start[ln] = (int)k;
            continue;
        }
        if (src[i] == '\r' && src[i + 1] == '\n')
            continue; /* a CRLF end is a line end; the CR is dropped */
        text[k] = src[i];
        line[k] = ln;
        k++;
        if (src[i] == '\n') {
            ln++;
            start[ln] = (int)k;
        }
    }
    line[k] = ln;
    *plen = k;
    *pline = line;
    *pstart = start;
    return text;
}

unsigned fnv_hash(const char *s, int n) { unsigned h = 2166136261u; for (int i = 0; i < n; i++) h = (h ^ (unsigned char)s[i]) * 16777619u; return h; }

static Token *tok_pool;

Token *tok_alloc(void) {
    Token *t = tok_pool;
    if (t) {
        tok_pool = t->next;
        memset(t, 0, sizeof *t);
        return t;
    }
    return xcalloc(1, sizeof *t);
}

void free_tokens(Token *t) { /* the structs only. str/wstr are shared with
                              * the macro bodies' copies (tok_copy) and die with them. */
    while (t) {
        Token *n = t->next;
        t->next = tok_pool; /* to the pool, not to free() */
        tok_pool = t;
        t = n;
    }
}

void free_tok1(Token *t) { /* one token struct (+ the strings it owns); does NOT follow next */
    if (!t->from_macro) {
        free(t->str);
        free((char *)t->wstr);
    }
    t->next = tok_pool;
    tok_pool = t;
}

void tok_drop(Token *t) { /* one struct to the pool; the strings are shared or taken */
    t->next = tok_pool;
    tok_pool = t;
}

void tok_pool_drain(void) { /* the pool's memory goes back to the OS */
    while (tok_pool) { Token *t = tok_pool->next; free(tok_pool); tok_pool = t; }
}

void free_tok_strings(Token *t) { /* structs + their str/wstr, after lower().
    * Macro expansions (from_macro) share the body's buffers, which pp_reset frees;
    * the rest own theirs (tok_copy shares with the consumed lexed list). */
    while (t) {
        Token *n = t->next;
        free_tok1(t);
        t = n;
    }
}

/* 5.2.1.1 translation phase 1 - each trigraph becomes its single character,
 * before line splicing (phase 2). In place: the replacements are shorter, so the
 * text shifts left; src belongs to the caller, which frees it after the tokens. */
static void phase1_trigraphs(char *src) {
    for (char *p = src; p[0] && p[1]; p++) {
        char r;
        if (p[0] != '?' || p[1] != '?')
            continue;
        switch (p[2]) {
        case '\'': r = '^'; break;
        case '!': r = '|'; break;
        case '-': r = '~'; break;
        case '(': r = '['; break;
        case ')': r = ']'; break;
        case '<': r = '{'; break;
        case '/': r = '\\'; break;
        case '=': r = '#'; break;
        case '>': r = '}'; break;
        default: continue;
        }
        *p = r;
        memmove(p + 1, p + 3, strlen(p + 3) + 1);
    }
}

Token *lex(const char *path, const char *src) {
    /* phase 2 first; the tokens point into the spliced text (it lives as long as src's owner
     * does, like the source itself). line and col are the physical ones of each spliced byte. */
    size_t len;
    int *lineof, *linestart;
    phase1_trigraphs((char *)src); /* phase 1 before phase 2 */
    char *text = phase2(src, &len, &lineof, &linestart);
    struct LexText *tn = xcalloc(1, sizeof *tn); /* dies with the tokens */
    tn->s = text;
    tn->next = lex_texts;
    lex_texts = tn;
    if (!cls['a']) cls_init(); /* once, lazily */
    int bol = 1, space = 0; /* at_bol and has_space of the next token */
    size_t i = 0;
    Token *head = NULL, **tail = &head;
    size_t cur_i = 0; /* a lazy monotone cursor gives line and start */
    int cur_ln = 1, cur_st = 0;
#define CUR(at) do { while (cur_i < (size_t)(at)) { if (text[cur_i] == '\n') { cur_ln++; cur_st = (int)cur_i + 1; } cur_i++; } } while (0)
/* line and column of position at; the spliced case keeps its per-byte arrays */
#define POS(at, ln, cc) do { \
        if (lineof) { (ln) = lineof[at]; (cc) = (int)((at) - (size_t)linestart[ln]) + 1; } \
        else { CUR(at); (ln) = cur_ln; (cc) = (int)((at) - (size_t)cur_st) + 1; } } while (0)

    for (;;) {
        char c = text[i];
        if (c == 0)
            break;
        if (cls[(unsigned char)c] & CK_WS) {
            i++;
            space = 1;
            continue;
        }
        if (c == '\n') {
            i++;
            bol = 1;
            space = 0;
            continue;
        }
        if (c == '/' && text[i + 1] == '/') {
            while (text[i] != 0 && text[i] != '\n')
                i++;
            space = 1;
            continue;
        }
        if (c == '/' && text[i + 1] == '*') {
            int cl, cc;
            POS(i, cl, cc);
            i += 2;
            int ok = 0;
            while (text[i] != 0) {
                if (text[i] == '*' && text[i + 1] == '/') {
                    i += 2;
                    ok = 1;
                    break;
                }
                i++;
            }
            if (!ok)
                lex_error(path, cl, cc, "unterminated comment");
            space = 1;
            continue;
        }
        int tl, tc;
        POS(i, tl, tc);
        size_t s = i;
        Token *t = tok_alloc(); /* was xcalloc per token */
        t->loc = text + i;
        t->file = path;
        t->line = tl;
        t->col = tc;
        t->at_bol = bol;
        t->has_space = space;
        bol = 0;
        space = 0;

        if (is_ident_start(c)
            && !(c == 'L' && (text[i + 1] == '\'' || text[i + 1] == '"'))) {
            while (is_ident_char(text[i]))
                i++;
            t->len = (int)(i - s);
            int kw = 0;
            if (t->len <= 15) /* the longest keyword is _Imaginary, 10 letters */
                kw = kw_lookup(text + s, t->len); /* hashed, not scanned */
            t->kind = kw ? TK_KEYWORD : TK_IDENT;
        } else if (c == '0' && (text[i + 1] == 'x' || text[i + 1] == 'X')) {
            if (!is_hex_digit(text[i + 2]) && !(text[i + 2] == '.' && is_hex_digit(text[i + 3]))) {
                /* 6.4.8 - "0x" on its own is a valid pp-number (a macro argument
                 * that is pasted, e.g. cat(0x,1F)); the token carries no value */
                i += 2;
                t->len = (int)(i - s);
                t->kind = TK_NUM;
            } else
            i += 2;
            t->val = 0;
            while (is_hex_digit(text[i])) {
                uint64_t d = (uint64_t)hex_val(text[i]); /* flag the overflow, keep wrapping */
                if (t->val > (UINT64_MAX - d) / 16)
                    t->too_big = 1;
                t->val = t->val * 16 + d;
                i++;
            }
            num_tail(text, &i, s, t, 1, path, tl, tc);
            t->len = (int)(i - s);
            t->kind = TK_NUM;
        } else if (c == '0' && (text[i + 1] == 'b' || text[i + 1] == 'B')) {
            /* 0b/0B binary constants (gcc takes them by default, C23 has them);
             * the suffixes and the type rules are a hexadecimal constant's (6.4.4.1).
             * "0b" on its own is a valueless pp-number like "0x". */
            i += 2;
            t->val = 0;
            while (text[i] == '0' || text[i] == '1') {
                if (t->val > (UINT64_MAX - (uint64_t)(text[i] - '0')) / 2)
                    t->too_big = 1; /* flag the overflow, keep wrapping */
                t->val = t->val * 2 + (uint64_t)(text[i] - '0');
                i++;
            }
            num_tail(text, &i, s, t, 1, path, tl, tc);
            t->len = (int)(i - s);
            t->kind = TK_NUM;
        } else if (c == '0') { /* 0 or octal */
            i++;
            t->val = 0;
            while (is_oct_digit(text[i])) {
                uint64_t d = (uint64_t)(text[i] - '0'); /* flag the overflow, keep wrapping */
                /* (UINT64_MAX - d) / 8 is this constant for every octal d
                 * (0..7); the per-digit 64-bit divide cost ~270M steps on gen7485. */
                if (t->val > 0x1FFFFFFFFFFFFFFFULL)
                    t->too_big = 1;
                t->val = t->val * 8 + d;
                i++;
            }
            /* 08 is not 0 and 8: a digit 8 or 9 after the octal digits makes the
             * token a pp-number, not a constant; the error is at its use
             * (6.4.4), not at lex time, so a skipped group's 08 stays legal */
            if (text[i] == '8' || text[i] == '9') {
                t->badnum = 1;
                i++;
            }
            num_tail(text, &i, s, t, 0, path, tl, tc);
            t->len = (int)(i - s);
            t->kind = TK_NUM;
        } else if ((c >= '1' && c <= '9') || (c == '.' && is_digit(text[i + 1]))) { /* decimal; a constant may start with a dot (C99 6.4.4.2) */
            t->val = 0;
            while (is_digit(text[i])) {
                uint64_t d = (uint64_t)(text[i] - '0'); /* flag the overflow, keep wrapping */
                /* (UINT64_MAX - d) / 10 == UINT64_MAX/10 - (d > 5), no divide */
                if (t->val > 1844674407370955161ULL - (d > 5))
                    t->too_big = 1;
                t->val = t->val * 10 + d;
                i++;
            }
            num_tail(text, &i, s, t, 2, path, tl, tc);
            t->len = (int)(i - s);
            t->kind = TK_NUM;
        } else if (c == 'L' && (text[i + 1] == '\'' || text[i + 1] == '"')) {
            /* Wide literals: L'c' is a long constant, L"..." an array of long. */
            const char *q = text + i + 2;
            if (text[i + 1] == '\'') {
                uint32_t v;
                if (q[0] == '\\')
                    q = escape_value(q, &v, path, tl, tc, 1, NULL, NULL);
                else if (q[0] == '\'' || q[0] == '\\' || q[0] == '\n' || q[0] == 0)
                    lex_error(path, tl, tc, "unterminated character constant");
                else if ((unsigned char)q[0] >= 0x80)
                    lex_error(path, tl, tc, "non-ASCII character in a wide literal");
                else {
                    v = (unsigned char)q[0];
                    q++;
                }
                if (q[0] != '\'')
                    lex_error(path, tl, tc, "unterminated character constant");
                q++;
                i = (size_t)(q - text);
                t->len = (int)(i - s);
                t->kind = TK_CHAR;
                t->wide = 1;
                t->val = (uint64_t)v;
            } else {
                size_t n = 0, cap = 8;
                uint32_t *buf = xcalloc(cap, sizeof *buf);
                for (;;) {
                    char d = q[0];
                    if (d == 0 || d == '\n')
                        lex_error(path, tl, tc, "unterminated string");
                    if (d == '"') {
                        q++;
                        break;
                    }
                    if (d == '\\') {
                        uint32_t v;
                        q = escape_value(q, &v, path, tl, tc, 1, NULL, NULL);
                        buf = wstr_grow(buf, &cap, n + 1);
                        buf[n++] = v;
                    } else {
                        if ((unsigned char)d >= 0x80)
                            lex_error(path, tl, tc, "non-ASCII character in a wide literal");
                        buf = wstr_grow(buf, &cap, n + 1);
                        buf[n++] = (unsigned char)d;
                        q++;
                    }
                }
                buf = wstr_grow(buf, &cap, n + 1);
                buf[n] = 0;
                i = (size_t)(q - text);
                t->len = (int)(i - s);
                t->kind = TK_STR;
                t->wide = 1;
                t->wstr = buf;
                t->str_len = (int)n;
            }
        } else if (c == '\'') {
            /* multi-character constants (C99 6.4.4.4p10): each character's
             * byte shifts in from the right ('ab' = 0x6162); past four characters
             * the uint32_t shift keeps the last four, as gcc does. */
            const char *q = text + i + 1;
            uint32_t v = 0;
            int nch = 0;
            int bad = 0;
            esc_bad = 0; /* for this literal's escapes */
            while (q[0] != '\'') {
                uint32_t cv;
                if (q[0] == '\\') {
                    q = escape_value(q, &cv, path, tl, tc, 0, NULL, NULL);
                    if (nch)
                        cv &= 0xFF;
                } else if (q[0] == '\n' || q[0] == 0) {
                    /* not an error yet: the token goes out with bad set and the
                     * preprocessor reports it only where it survives, so an apostrophe
                     * in a skipped group (don't) is fine (C99 6.4p3 leaves it undefined) */
                    bad = 1;
                    break;
                } else if (q[0] == '\'' || q[0] == '\\')
                    lex_error(path, tl, tc, "unterminated character constant");
                else {
                    cv = (unsigned char)q[0];
                    q++;
                }
                v = (v << 8) | cv;
                nch++;
            }
            if (nch == 0 && !bad)
                lex_error(path, tl, tc, "unterminated character constant");
            if (!bad)
                q++;
            i = (size_t)(q - text);
            t->len = (int)(i - s);
            t->kind = TK_CHAR;
            t->bad = (unsigned)bad;
            t->badesc = (unsigned)esc_bad;
            t->val = nch == 1 ? (uint64_t)(int64_t)(int8_t)v
                              : (uint64_t)(int64_t)(int32_t)v;
        } else if (c == '"') {
            const char *q = text + i + 1;
            size_t n = 0, cap = 32;
            char *buf = xcalloc(cap, 1);
            int bad = 0; /* as for the character constant above */
            esc_bad = 0; /* for this literal's escapes */
            for (;;) {
                char d = q[0];
                if (d == 0 || d == '\n') {
                    bad = 1;
                    break;
                }
                if (d == '"') {
                    q++;
                    break;
                }
                if (d == '\\') {
                    uint32_t v;
                    char ub[9];
                    int un = 0;
                    q = escape_value(q, &v, path, tl, tc, 0, ub, &un); /* \u \U go in as UTF-8 */
                    buf = str_grow(buf, &cap, (size_t)n + (size_t)(un ? un : 1));
                    if (un) {
                        for (int j = 0; j < un; j++)
                            buf[n++] = ub[j];
                    } else {
                        buf[n++] = (char)v;
                    }
                } else {
                    buf = str_grow(buf, &cap, n + 1);
                    buf[n++] = d;
                    q++;
                }
            }
            i = (size_t)(q - text);
            t->len = (int)(i - s);
            t->kind = TK_STR;
            t->bad = (unsigned)bad;
            t->badesc = (unsigned)esc_bad;
            buf = str_grow(buf, &cap, n + 1);
            buf[n] = 0;
            t->str = buf;
            t->str_len = (int)n;
        } else {
            /* the C standard makes an invalid character implementation-defined; the lexer
             * emits the one character as a token of its own, like gcc does, and a length of
             * 1 covers both an invalid character and the single-character punctuators */
            size_t n = punct_len(c, text[i + 1], text[i + 2]);
            t->kind = TK_PUNCT;
            t->len = (int)n;
            i += n;
        }

        *tail = t;
        tail = &t->next;
    }
    Token *eof = xcalloc(1, sizeof *eof);
    eof->kind = TK_EOF;
    eof->file = path;
    eof->loc = text + i;
    POS(i, eof->line, eof->col);
    *tail = eof;
    if (lineof) { /* the spliced case still builds them; line/col are copied by value */
        free(lineof);
        free(linestart);
    }
    return head; /* head is the eof token when there are no other tokens */
}

int tok_is(const Token *tok, const char *s) {
    if (tok->kind != TK_KEYWORD && tok->kind != TK_PUNCT)
        return 0;
    const char *a = tok->loc;
    int n = 0;
    for (; n < tok->len; n++)
        if (a[n] != s[n])
            return 0;
    return s[n] == '\0';
}
