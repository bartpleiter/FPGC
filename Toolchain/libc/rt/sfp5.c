/* sfp5: the single-precision comparisons. s5_nan is local to this file, as the
 * files are compiled one by one. */
static int s5_nan(unsigned a) { return (a >> 23 & 0xFF) == 0xFF && (a & 0x7FFFFF); }
int __b32_seq(unsigned a, unsigned b) {
    if (s5_nan(a) || s5_nan(b)) return 0;
    return a == b || (!(a & 0x7FFFFFFFu) && !(b & 0x7FFFFFFFu)); /* +-0 equal */
}
int __b32_sne(unsigned a, unsigned b) { return !__b32_seq(a, b); }
int __b32_slt(unsigned a, unsigned b) {
    int sa, sb; unsigned xa, xb;
    if (s5_nan(a) || s5_nan(b)) return 0;
    sa = a >> 31; sb = b >> 31;
    xa = a & 0x7FFFFFFFu; xb = b & 0x7FFFFFFFu;
    if (!xa && !xb) return 0; /* +-0 compare equal */
    if (sa != sb) return sa;
    if (sa) return xb < xa;
    return xa < xb;
}
int __b32_sle(unsigned a, unsigned b) { return __b32_seq(a, b) || __b32_slt(a, b); }