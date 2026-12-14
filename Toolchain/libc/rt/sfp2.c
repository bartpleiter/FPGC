/* sfp2: the single-precision soft float runtime unit. Multiplication:
   the 24x24 -> 48-bit product is built from 12-bit halves, so no 64-bit
   piece is needed; it is rounded once to nearest-even. */
static int s2_nan(unsigned a) { return (a >> 23 & 0xFF) == 0xFF && (a & 0x7FFFFF); }
static unsigned s2_abs0(unsigned a) { return a & 0x7FFFFFFFu; }
unsigned __b32_smul(unsigned a, unsigned b) {
    int sa, sb, ea, eb, e, bl, d;
    unsigned ma, mb, ah, al, bh, bll, t2, t1, t0, w1, w0, q, m, g, st, t;
    if (s2_nan(a) || s2_nan(b)) return 0x7FC00000u;
    sa = a >> 31; sb = b >> 31;
    if (s2_abs0(a) == 0x7F800000u || s2_abs0(b) == 0x7F800000u) {
        if (!s2_abs0(a) || !s2_abs0(b)) return 0x7FC00000u;
        return (unsigned)(sa ^ sb) << 31 | 0x7F800000u;
    }
    if (!s2_abs0(a) || !s2_abs0(b)) return (unsigned)(sa ^ sb) << 31;
    ea = (int)(a >> 23 & 0xFF); ma = a & 0x7FFFFFu;
    if (ea) ma |= 1u << 23;
    else { ea = 1; while (!(ma >> 23)) { ma <<= 1; ea--; } }
    eb = (int)(b >> 23 & 0xFF); mb = b & 0x7FFFFFu;
    if (eb) mb |= 1u << 23;
    else { eb = 1; while (!(mb >> 23)) { mb <<= 1; eb--; } }
    /* p = ma * mb, 2^46 <= p < 2^48, in three words: p = t2*2^24 + t1*2^12 + t0 */
    ah = ma >> 12; al = ma & 0xFFFu;
    bh = mb >> 12; bll = mb & 0xFFFu;
    t2 = ah * bh;
    t1 = ah * bll + al * bh;
    t0 = al * bll;
    /* carry t0's top 12 bits into t1, then t1's into t2: p = q*2^24 + w1*2^12 + w0 */
    w0 = t0 & 0xFFFu;
    t1 += t0 >> 12;
    w1 = t1 & 0xFFFu;
    q = t2 + (t1 >> 12);
    bl = 1; for (t = q; t >>= 1;) bl++; /* 23 or 24: q < 2^24, p < 2^48 */
    if (bl == 24) { /* m = q, the guard is bit 23 of r = w1*2^12 + w0 */
        m = q;
        g = w1 >> 11;
        st = (w1 & 0x7FFu) != 0 || w0 != 0;
    } else {
        m = (q << 1) | (w1 >> 11);
        g = (w1 >> 10) & 1;
        st = (w1 & 0x3FFu) != 0 || w0 != 0;
    }
    e = ea + eb + bl - 150;
    if (e <= 0) {
        if (1 - e >= 25) return (unsigned)(sa ^ sb) << 31;
        d = 1 - e;
        t = (m >> (d - 1)) & 1;
        st = st || g || (m & ((1u << (d - 1)) - 1)) != 0;
        g = t; m >>= d;
        if (g && (st || (m & 1))) {
            m++;
            if (m >> 23) return (unsigned)(sa ^ sb) << 31 | 1u << 23;
        }
        return (unsigned)(sa ^ sb) << 31 | (m & 0x7FFFFFu);
    }
    if (g && (st || (m & 1))) { m++; if (m >> 24) { m >>= 1; e++; } }
    if (e > 254) return (unsigned)(sa ^ sb) << 31 | 0x7F800000u;
    return (unsigned)(sa ^ sb) << 31 | (unsigned)e << 23 | (m & 0x7FFFFFu);
}