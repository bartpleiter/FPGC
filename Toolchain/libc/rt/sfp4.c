/* sfp4: the single-precision soft float runtime unit: conversions.
   int/long long -> float bits (nearest-even, like the hardware cvt), and
   float bits -> int/long long (truncate toward zero; out of range gives the
   x86 cvtss2si result, INT_MIN / 2^63). The other direction pair -- float
   bits to double bits and back -- is __b32_f2d and __b32_d2f in fp5.c,
   which take and return the float bits in their low 32 already. */
unsigned __b32_u2f(unsigned long long a) {
    int bl, sh; unsigned m, g, st; unsigned long long t;
    if (!a) return 0;
    bl = 1; for (t = a; t >>= 1;) bl++;
    if (bl <= 24) return (unsigned)(126 + bl) << 23 | ((a << (24 - bl)) & 0x7FFFFFu);
    sh = bl - 24;
    m = (unsigned)(a >> sh); g = (unsigned)((a >> (sh - 1)) & 1);
    st = (a & ((1ULL << (sh - 1)) - 1)) != 0;
    if (g && (st || (m & 1))) { m++; if (m >> 24) { m >>= 1; bl++; } }
    return (unsigned)(126 + bl) << 23 | (m & 0x7FFFFFu);
}
/* LLONG_MIN's magnitude fits unsigned long long, as in __b32_i2d. */
unsigned __b32_i2f(long long a) {
    unsigned long long u = (unsigned long long)a;
    return (u >> 63 ? 1u << 31 : 0) | __b32_u2f(u >> 63 ? ~u + 1 : u);
}
int __b32_f2i(unsigned a) {
    int ea, e, s; unsigned m, r;
    ea = (int)(a >> 23 & 0xFF);
    s = (int)(a >> 31);
    if (ea == 0xFF && (a & 0x7FFFFFu)) return (int)0x80000000U; /* NaN */
    m = a & 0x7FFFFFu;
    if (ea) m |= 1u << 23;
    if (!m) return 0;
    e = ea ? ea - 127 : -126;
    while (!(m >> 23)) { m <<= 1; e--; } /* subnormal */
    if (e < 0) return 0;
    if (e >= 31) return (int)0x80000000U; /* inf/out of range: x86 cvtss2si */
    r = e >= 23 ? (unsigned)m << (e - 23) : m >> (23 - e);
    if (s) r = 0u - r;
    return (int)r;
}
long long __b32_f2l(unsigned a) {
    int ea, e, s; unsigned m; unsigned long long r;
    ea = (int)(a >> 23 & 0xFF);
    s = (int)(a >> 31);
    if (ea == 0xFF && (a & 0x7FFFFFu)) return 1ULL << 63; /* NaN */
    m = a & 0x7FFFFFu;
    if (ea) m |= 1u << 23;
    if (!m) return 0;
    e = ea ? ea - 127 : -126;
    while (!(m >> 23)) { m <<= 1; e--; }
    if (e < 0) return 0;
    if (e >= 63) return 1ULL << 63; /* x86 cvtss2si: inf/out of range */
    r = e >= 23 ? (unsigned long long)m << (e - 23) : m >> (23 - e);
    if (s) r = 0ULL - r;
    return (long long)r;
}