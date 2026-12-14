/* fp2: the double-precision floating point in software, a member of librt.a. */
extern int __b32_dnan(unsigned long long); extern unsigned long long __b32_dabs0(unsigned long long); extern unsigned long long __b32_u2d(unsigned long long); extern unsigned long long __b32_i2d(long long);
unsigned long long __b32_dadd(unsigned long long a, unsigned long long b) {
    int sa, sb, ea, eb, e, k, sh, bl, B, d;
    unsigned long long ma, mb, m, g, st, h, l, t, big;
    if (__b32_dnan(a) || __b32_dnan(b)) return 0x7FF8000000000000ULL;
    sa = a >> 63; sb = b >> 63;
    if (__b32_dabs0(a) == 0x7FF0000000000000ULL || __b32_dabs0(b) == 0x7FF0000000000000ULL)
        return (__b32_dabs0(a) == 0x7FF0000000000000ULL && __b32_dabs0(b) == 0x7FF0000000000000ULL && sa != sb)
            ? 0x7FF8000000000000ULL : (__b32_dabs0(a) == 0x7FF0000000000000ULL ? a : b); /* inf +- inf: NaN only with opposite signs */
    if (__b32_dabs0(a) == 0) {
        if (__b32_dabs0(b) == 0) return (unsigned long long)(sa & sb) << 63; /* (-0)+(-0) = -0, else +0 */
        return b;
    }
    if (__b32_dabs0(b) == 0) return a;
    ea = (int)(a >> 52 & 0x7FF); ma = a & 0xFFFFFFFFFFFFFULL;
    if (ea) ma |= 1ULL << 52;
    else { ea = 1; while (!(ma >> 52)) { ma <<= 1; ea--; } }
    eb = (int)(b >> 52 & 0x7FF); mb = b & 0xFFFFFFFFFFFFFULL;
    if (eb) mb |= 1ULL << 52;
    else { eb = 1; while (!(mb >> 52)) { mb <<= 1; eb--; } }
    big = a;
    if (ea < eb || (ea == eb && ma < mb)) {
        t = ma; ma = mb; mb = t; e = ea; ea = eb; eb = e; big = b;
    }
    if (sa == sb) {
        k = ea - eb; e = ea;
        if (k == 0) { m = ma + mb; g = 0; st = 0; }
        else if (k >= 54) { m = ma; g = 0; st = mb != 0; }
        else {
            g = (mb >> (k - 1)) & 1;
            st = (mb & ((1ULL << (k - 1)) - 1)) != 0;
            m = ma + (mb >> k);
        }
        if (m >> 53) { t = m & 1; m >>= 1; st = st | g; g = t; e++; }
    } else {
        k = ea - eb;
        sa = (int)(big >> 63); /* the result takes the sign of the larger operand */
        /* k >= 55: |b| is below half an ulp even in the lower binade.
           k == 54 with ma a power of two can still cross the binade. */
        if (k >= 55 || (k == 54 && ma != (1ULL << 52))) return big;
        if (k == 0) {
            if (ma == mb) return 0; /* x - x = +0 */
            h = 0; l = ma - mb;
        } else {
            sh = 64 - k;
            h = ma >> sh;
            l = (ma & ((1ULL << sh) - 1)) << k; /* h*2^64 + l = ma*2^k */
            if (l < mb) { h--; l -= mb; } else l -= mb; /* |a| >= |b|: one borrow at most */
        }
        if (h) { bl = 1; for (t = h; t >>= 1;) bl++; B = 64 + bl; }
        else if (!l) return 0;
        else { B = 1; for (t = l; t >>= 1;) B++; }
        if (B >= 54) {
            if (h) {
                m = (h << (53 - bl)) | (l >> (bl + 11));
                g = (l >> (bl + 10)) & 1;
                st = (l & ((1ULL << (bl + 10)) - 1)) != 0;
            } else {
                m = l >> (B - 53); g = (l >> (B - 54)) & 1;
                st = (l & ((1ULL << (B - 54)) - 1)) != 0;
            }
            e = eb + B - 53;
        } else {
            m = l << (53 - B); g = 0; st = 0; e = eb + B - 53;
        }
    }
    if (e <= 0) {
        if (1 - e >= 54) return (unsigned long long)sa << 63;
        d = 1 - e;
        t = (m >> (d - 1)) & 1;
        st = st || g || (m & ((1ULL << (d - 1)) - 1)) != 0;
        g = t; m >>= d;
        if (g && (st || (m & 1))) {
            m++;
            if (m >> 52) return (unsigned long long)sa << 63 | 1ULL << 52;
        }
        return (unsigned long long)sa << 63 | (m & 0xFFFFFFFFFFFFFULL);
    }
    if (g && (st || (m & 1))) { m++; if (m >> 53) { m >>= 1; e++; } }
    if (e > 2046) return (unsigned long long)sa << 63 | 0x7FF0000000000000ULL;
    return (unsigned long long)sa << 63 | (unsigned long long)e << 52 | (m & 0xFFFFFFFFFFFFFULL);
}
