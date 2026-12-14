/* sfp1: single-precision add, negate, !=0. A float is its 32 IEEE 754
 * single bits in one register; round to nearest even, subnormals, signed
 * zeros, inf and NaN as the hardware does. The comparisons are in sfp5.c. */
static int s_nan(unsigned a) { return (a >> 23 & 0xFF) == 0xFF && (a & 0x7FFFFF); }
unsigned __b32_sneg(unsigned a) { return a ^ 0x80000000u; }
int __b32_sne0(unsigned a) { return (a & 0x7FFFFFFFu) != 0; }
/* a + b, rounded once to nearest-even. Significands normalize to
   2^23 <= m < 2^24, value = m * 2^(e-150); every piece fits a word. */
unsigned __b32_sadd(unsigned a, unsigned b) {
    int sa, sb, ea, eb, e, k, sh, bl, B, d;
    unsigned ma, mb, m, g, st, h, l, t, big;
    unsigned xa = a & 0x7FFFFFFFu, xb = b & 0x7FFFFFFFu;
    if (s_nan(a) || s_nan(b)) return 0x7FC00000u;
    sa = a >> 31; sb = b >> 31;
    if (xa == 0x7F800000u || xb == 0x7F800000u)
        return (xa == 0x7F800000u && xb == 0x7F800000u && sa != sb)
            ? 0x7FC00000u : (xa == 0x7F800000u ? a : b); /* inf +- inf: NaN only with opposite signs */
    if (!xa) {
        if (!xb) return (unsigned)(sa & sb) << 31; /* (-0)+(-0) = -0, else +0 */
        return b;
    }
    if (!xb) return a;
    ea = (int)(a >> 23 & 0xFF); ma = a & 0x7FFFFFu;
    if (ea) ma |= 1u << 23;
    else { ea = 1; while (!(ma >> 23)) { ma <<= 1; ea--; } }
    eb = (int)(b >> 23 & 0xFF); mb = b & 0x7FFFFFu;
    if (eb) mb |= 1u << 23;
    else { eb = 1; while (!(mb >> 23)) { mb <<= 1; eb--; } }
    big = a;
    if (ea < eb || (ea == eb && ma < mb)) {
        t = ma; ma = mb; mb = t; e = ea; ea = eb; eb = e; big = b;
    }
    if (sa == sb) {
        k = ea - eb; e = ea;
        if (k == 0) { m = ma + mb; g = 0; st = 0; }
        else if (k >= 26) { m = ma; g = 0; st = mb != 0; }
        else {
            g = (mb >> (k - 1)) & 1;
            st = (mb & ((1u << (k - 1)) - 1)) != 0;
            m = ma + (mb >> k);
        }
        if (m >> 24) { t = m & 1; m >>= 1; st = st | g; g = t; e++; }
    } else {
        k = ea - eb;
        sa = (int)(big >> 31); /* the result takes the sign of the larger operand */
        /* k >= 27: |b| is below half an ulp even in the lower binade.
           k == 26 with ma a power of two can still cross the binade. */
        if (k >= 27 || (k == 26 && ma != (1u << 23))) return big;
        if (k == 0) {
            if (ma == mb) return 0; /* x - x = +0 */
            h = 0; l = ma - mb;
        } else {
            sh = 32 - k;
            h = ma >> sh;
            l = (ma & ((1u << sh) - 1)) << k; /* h*2^32 + l = ma*2^k */
            if (l < mb) { h--; l -= mb; } else l -= mb; /* |a| >= |b|: one borrow at most */
        }
        if (h) { bl = 1; for (t = h; t >>= 1;) bl++; B = 32 + bl; }
        else if (!l) return 0;
        else { B = 1; for (t = l; t >>= 1;) B++; }
        if (B >= 25) {
            if (h) {
                m = (h << (24 - bl)) | (l >> (bl + 8));
                g = (l >> (bl + 7)) & 1;
                st = (l & ((1u << (bl + 7)) - 1)) != 0;
            } else {
                m = l >> (B - 24); g = (l >> (B - 25)) & 1;
                st = (l & ((1u << (B - 25)) - 1)) != 0;
            }
            e = eb + B - 24;
        } else {
            m = l << (24 - B); g = 0; st = 0; e = eb + B - 24;
        }
    }
    if (e <= 0) {
        if (1 - e >= 25) return (unsigned)sa << 31;
        d = 1 - e;
        t = (m >> (d - 1)) & 1;
        st = st || g || (m & ((1u << (d - 1)) - 1)) != 0;
        g = t; m >>= d;
        if (g && (st || (m & 1))) {
            m++;
            if (m >> 23) return (unsigned)sa << 31 | 1u << 23;
        }
        return (unsigned)sa << 31 | (m & 0x7FFFFFu);
    }
    if (g && (st || (m & 1))) { m++; if (m >> 24) { m >>= 1; e++; } }
    if (e > 254) return (unsigned)sa << 31 | 0x7F800000u;
    return (unsigned)sa << 31 | (unsigned)e << 23 | (m & 0x7FFFFFu);
}