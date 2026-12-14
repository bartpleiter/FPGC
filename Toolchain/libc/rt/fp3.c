/* fp3: the double-precision floating point in software, a member of librt.a. */
extern int __b32_dnan(unsigned long long); extern unsigned long long __b32_dabs0(unsigned long long); extern unsigned long long __b32_u2d(unsigned long long); extern unsigned long long __b32_i2d(long long);
/* exact 53x53 -> 106-bit product, rounded once to nearest-even. */
unsigned long long __b32_dmul(unsigned long long a, unsigned long long b) {
    int sa, sb, ea, eb, e, bl, d;
    unsigned long long ma, mb, ah, al, bh, bll, hi, mid, lo, m, g, st, t;
    if (__b32_dnan(a) || __b32_dnan(b)) return 0x7FF8000000000000ULL;
    sa = a >> 63; sb = b >> 63;
    if (__b32_dabs0(a) == 0x7FF0000000000000ULL || __b32_dabs0(b) == 0x7FF0000000000000ULL) {
        if (__b32_dabs0(a) == 0 || __b32_dabs0(b) == 0) return 0x7FF8000000000000ULL;
        return (unsigned long long)(sa ^ sb) << 63 | 0x7FF0000000000000ULL;
    }
    if (__b32_dabs0(a) == 0 || __b32_dabs0(b) == 0) return (unsigned long long)(sa ^ sb) << 63;
    ea = (int)(a >> 52 & 0x7FF); ma = a & 0xFFFFFFFFFFFFFULL;
    if (ea) ma |= 1ULL << 52;
    else { ea = 1; while (!(ma >> 52)) { ma <<= 1; ea--; } }
    eb = (int)(b >> 52 & 0x7FF); mb = b & 0xFFFFFFFFFFFFFULL;
    if (eb) mb |= 1ULL << 52;
    else { eb = 1; while (!(mb >> 52)) { mb <<= 1; eb--; } }
    ah = ma >> 32; al = ma & 0xFFFFFFFFULL;
    bh = mb >> 32; bll = mb & 0xFFFFFFFFULL;
    hi = ah * bh;
    mid = ah * bll + al * bh;
    lo = al * bll;
    mid += lo >> 32;
    lo &= 0xFFFFFFFFULL;
    hi += mid >> 32;
    mid &= 0xFFFFFFFFULL;
    bl = 1; for (t = hi; t >>= 1;) bl++;
    m = (hi << (53 - bl)) | ((mid >> (bl - 21)) & ((1ULL << (53 - bl)) - 1));
    g = (mid >> (bl - 22)) & 1;
    st = lo != 0 || (mid & ((1ULL << (bl - 22)) - 1)) != 0;
    e = ea + eb + bl - 1064;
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
/* long division of the two significands, 53 quotient bits plus a
   guard bit and a sticky bit from the final remainder. */
