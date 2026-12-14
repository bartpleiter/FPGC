/* fp5: the double-precision floating point in software, a member of librt.a. */
extern int __b32_dnan(unsigned long long); extern unsigned long long __b32_dabs0(unsigned long long); extern unsigned long long __b32_u2d(unsigned long long); extern unsigned long long __b32_i2d(long long);
unsigned long long __b32_f2d(unsigned long long a) {
    int ea, e; unsigned long long m;
    ea = (int)(a >> 23 & 0xFF);
    m = a & 0x7FFFFFULL;
    if (ea == 0xFF)
        return (a & 0x80000000ULL) << 32 | 0x7FF0000000000000ULL | (m ? 1ULL << 51 : 0);
    if (!ea && !m) return (a & 0x80000000ULL) << 32;
    m |= ea ? 1ULL << 23 : 0;
    e = ea ? ea - 127 : -126;
    while (!(m >> 23)) { m <<= 1; e--; }
    return (a & 0x80000000ULL) << 32 | (unsigned long long)(e + 1023) << 52 | (m & 0x7FFFFFULL) << 29;
}
/* double bits to float bits, nearest-even, subnormals included. */
int __b32_d2f(unsigned long long a) {
    int ea, e, s, d; unsigned long long m, r, g, st;
    ea = (int)(a >> 52 & 0x7FF);
    s = (int)((a >> 32) & 0x80000000ULL);
    if (ea == 0x7FF) /* inf or NaN: keep the kind, quiet the payload */
        return s | 0x7F800000 | ((a & 0xFFFFFFFFFFFFFULL) ? 1 << 22 : 0);
    m = a & 0xFFFFFFFFFFFFFULL;
    if (ea) m |= 1ULL << 52;
    if (!m) return s; /* +-0 */
    e = ea ? ea - 1023 : -1022;
    while (!(m >> 52)) { m <<= 1; e--; } /* subnormal double */
    if (e > 127) return s | 0x7F800000;
    if (e >= -126) {
        r = m >> 29; g = (m >> 28) & 1; st = (m & 0xFFFFFFFULL) != 0;
        if (g && (st || (r & 1))) { r++; if (r >> 24) { r >>= 1; e++; } }
        return s | (e + 127) << 23 | (int)(r & 0x7FFFFFULL);
    }
    d = -e - 97;
    if (d >= 54) return s;
    r = d >= 53 ? 0 : m >> d;
    g = (m >> (d - 1)) & 1;
    st = (m & ((1ULL << (d - 1)) - 1)) != 0;
    if (g && (st || (r & 1))) { r++; if (r == (1ULL << 23)) return s | 1 << 23; }
    return s | (int)(r & 0x7FFFFFULL);
}
unsigned long long __b32_u2d(unsigned long long a) {
    int bl, sh; unsigned long long m, g, st, t;
    if (!a) return 0;
    bl = 1; for (t = a; t >>= 1;) bl++;
    if (bl <= 53) return ((unsigned long long)(1022 + bl) << 52) | ((a << (53 - bl)) & 0xFFFFFFFFFFFFFULL);
    sh = bl - 53;
    m = a >> sh; g = (a >> (sh - 1)) & 1; st = (a & ((1ULL << (sh - 1)) - 1)) != 0;
    if (g && (st || (m & 1))) { m++; if (m >> 53) { m >>= 1; bl++; } }
    return (unsigned long long)(1022 + bl) << 52 | (m & 0xFFFFFFFFFFFFFULL);
}
/* long long to double bits; u2d rounds, so only the sign and the
   magnitude are taken here (LLONG_MIN's magnitude fits unsigned). */
unsigned long long __b32_i2d(long long a) {
    unsigned long long u = (unsigned long long)a;
    return (u >> 63 ? 1ULL << 63 : 0) | __b32_u2d(u >> 63 ? ~u + 1 : u);
}
/* double to int/long long, truncate toward zero; out of range
   gives the x86 cvttsd2si result (INT_MIN / 2^63). */
int __b32_d2i(unsigned long long a) {
    int ea, e, s; unsigned long long m, r;
    ea = (int)(a >> 52 & 0x7FF);
    s = a >> 63;
    if (__b32_dnan(a)) return (int)0x80000000U;
    m = a & 0xFFFFFFFFFFFFFULL;
    if (ea) m |= 1ULL << 52;
    if (!m) return 0;
    e = ea ? ea - 1023 : -1022;
    while (!(m >> 52)) { m <<= 1; e--; }
    if (e < 0) return 0;
    if (e >= 31) return (int)0x80000000U; /* x86: inf/out of range */
    r = m >> (52 - e);
    if (s) r = (unsigned long long)0 - r;
    return (int)r;
}
