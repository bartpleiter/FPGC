/* sfp3: the single-precision soft float runtime unit: division, the
   bit-serial __b32_ddiv of fp4.c with the widths of a single (24-bit
   significand, 2^23 <= m < 2^24): the remainder stays below the divisor, so
   every piece fits a 32-bit word. Round to nearest-even, subnormals included. */
static int s3_nan(unsigned a) { return (a >> 23 & 0xFF) == 0xFF && (a & 0x7FFFFF); }
static unsigned s3_abs0(unsigned a) { return a & 0x7FFFFFFFu; }
unsigned __b32_sdiv(unsigned a, unsigned b) {
    int sa, sb, ea, eb, e, lead, i, d;
    unsigned ma, mb, q, r, m, g, st, t;
    if (s3_nan(a) || s3_nan(b)) return 0x7FC00000u;
    sa = a >> 31; sb = b >> 31;
    if (s3_abs0(a) == 0x7F800000u)
        return s3_abs0(b) == 0x7F800000u ? 0x7FC00000u
             : (unsigned)(sa ^ sb) << 31 | 0x7F800000u;
    if (s3_abs0(b) == 0x7F800000u) return (unsigned)(sa ^ sb) << 31; /* x / inf = +-0 */
    if (s3_abs0(b) == 0) {
        if (s3_abs0(a) == 0) return 0x7FC00000u; /* 0/0 = NaN */
        return (unsigned)(sa ^ sb) << 31 | 0x7F800000u;
    }
    if (s3_abs0(a) == 0) return (unsigned)(sa ^ sb) << 31;
    ea = (int)(a >> 23 & 0xFF); ma = a & 0x7FFFFFu;
    if (ea) ma |= 1u << 23;
    else { ea = 1; while (!(ma >> 23)) { ma <<= 1; ea--; } }
    eb = (int)(b >> 23 & 0xFF); mb = b & 0x7FFFFFu;
    if (eb) mb |= 1u << 23;
    else { eb = 1; while (!(mb >> 23)) { mb <<= 1; eb--; } }
    q = 0; r = ma;
    lead = r >= mb;
    if (lead) { r -= mb; q = 1; }
    for (i = 0; i < 23; i++) {
        r <<= 1; q <<= 1;
        if (r >= mb) { r -= mb; q |= 1; }
    }
    m = lead ? q : q << 1;
    e = ea - eb + 127 - (lead ? 0 : 1);
    if (!lead) { /* the remainder spans two bits below the kept window */
        r = 2 * r;
        if (r >= mb) { m++; r -= mb; }
    }
    g = 2 * r >= mb;
    st = (2 * r) % mb != 0;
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