/* fp4: the double-precision floating point in software, a member of librt.a. */
extern int __b32_dnan(unsigned long long); extern unsigned long long __b32_dabs0(unsigned long long); extern unsigned long long __b32_u2d(unsigned long long); extern unsigned long long __b32_i2d(long long);
unsigned long long __b32_ddiv(unsigned long long a, unsigned long long b) {
    int sa, sb, ea, eb, e, lead, i, d;
    unsigned long long ma, mb, q, r, m, g, st, t;
    if (__b32_dnan(a) || __b32_dnan(b)) return 0x7FF8000000000000ULL;
    sa = a >> 63; sb = b >> 63;
    if (__b32_dabs0(a) == 0x7FF0000000000000ULL)
        return __b32_dabs0(b) == 0x7FF0000000000000ULL ? 0x7FF8000000000000ULL
             : (unsigned long long)(sa ^ sb) << 63 | 0x7FF0000000000000ULL;
    if (__b32_dabs0(b) == 0x7FF0000000000000ULL) return (unsigned long long)(sa ^ sb) << 63;
    if (__b32_dabs0(b) == 0) {
        if (__b32_dabs0(a) == 0) return 0x7FF8000000000000ULL;
        return (unsigned long long)(sa ^ sb) << 63 | 0x7FF0000000000000ULL;
    }
    if (__b32_dabs0(a) == 0) return (unsigned long long)(sa ^ sb) << 63;
    ea = (int)(a >> 52 & 0x7FF); ma = a & 0xFFFFFFFFFFFFFULL;
    if (ea) ma |= 1ULL << 52;
    else { ea = 1; while (!(ma >> 52)) { ma <<= 1; ea--; } }
    eb = (int)(b >> 52 & 0x7FF); mb = b & 0xFFFFFFFFFFFFFULL;
    if (eb) mb |= 1ULL << 52;
    else { eb = 1; while (!(mb >> 52)) { mb <<= 1; eb--; } }
    q = 0; r = ma;
    lead = r >= mb;
    if (lead) { r -= mb; q = 1; }
    for (i = 0; i < 52; i++) {
        r <<= 1; q <<= 1;
        if (r >= mb) { r -= mb; q |= 1; }
    }
    m = lead ? q : q << 1;
    e = ea - eb + 1023 - (lead ? 0 : 1);
    if (!lead) { /* the remainder spans two bits below the kept window */
        r = 2 * r;
        if (r >= mb) { m++; r -= mb; }
    }
    g = 2 * r >= mb;
    st = (2 * r) % mb != 0;
    if (e <= 0) {
        if (1 - e >= 54) return (unsigned long long)(sa ^ sb) << 63;
        d = 1 - e;
        t = (m >> (d - 1)) & 1;
        st = st || g || (m & ((1ULL << (d - 1)) - 1)) != 0;
        g = t; m >>= d;
        if (g && (st || (m & 1))) {
            m++;
            if (m >> 52) return (unsigned long long)(sa ^ sb) << 63 | 1ULL << 52;
        }
        return (unsigned long long)(sa ^ sb) << 63 | (m & 0xFFFFFFFFFFFFFULL);
    }
    if (g && (st || (m & 1))) { m++; if (m >> 53) { m >>= 1; e++; } }
    if (e > 2046) return (unsigned long long)(sa ^ sb) << 63 | 0x7FF0000000000000ULL;
    return (unsigned long long)(sa ^ sb) << 63 | (unsigned long long)e << 52 | (m & 0xFFFFFFFFFFFFFULL);
}
int __b32_deq(unsigned long long a, unsigned long long b) {
    if (__b32_dnan(a) || __b32_dnan(b)) return 0;
    return a == b || (!__b32_dabs0(a) && !__b32_dabs0(b)); /* +-0 equal */
}
int __b32_dne(unsigned long long a, unsigned long long b) { return !__b32_deq(a, b); }
int __b32_dlt(unsigned long long a, unsigned long long b) {
    int sa, sb; unsigned long long xa, xb;
    if (__b32_dnan(a) || __b32_dnan(b)) return 0;
    sa = a >> 63; sb = b >> 63;
    xa = __b32_dabs0(a); xb = __b32_dabs0(b);
    if (!xa && !xb) return 0; /* +-0 compare equal */
    if (sa != sb) return sa;
    if (sa) return xb < xa;
    return xa < xb;
}
int __b32_dle(unsigned long long a, unsigned long long b) { return __b32_deq(a, b) || __b32_dlt(a, b); }
int __b32_dne0(unsigned long long a) { return __b32_dabs0(a) != 0; }
/* float bits (in the low 32) to double bits, nearest-even. */
