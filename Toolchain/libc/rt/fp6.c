/* fp6: the double-precision floating point in software, a member of librt.a. */
extern int __b32_dnan(unsigned long long); extern unsigned long long __b32_dabs0(unsigned long long); extern unsigned long long __b32_u2d(unsigned long long); extern unsigned long long __b32_i2d(long long);
unsigned long long __b32_d2l(unsigned long long a) {
    int ea, e, s; unsigned long long m, r;
    ea = (int)(a >> 52 & 0x7FF);
    s = a >> 63;
    if (__b32_dnan(a)) return 1ULL << 63;
    m = a & 0xFFFFFFFFFFFFFULL;
    if (ea) m |= 1ULL << 52;
    if (!m) return 0;
    e = ea ? ea - 1023 : -1022;
    while (!(m >> 52)) { m <<= 1; e--; }
    if (e < 0) return 0;
    if (e >= 63) return 1ULL << 63; /* x86: inf/out of range */
    r = e >= 52 ? m << (e - 52) : m >> (52 - e);
    if (s) r = (unsigned long long)0 - r;
    return r;
}
