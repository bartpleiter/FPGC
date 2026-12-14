/* div: the 64-bit division in software, a member of librt.a. */
static unsigned nlz(unsigned x)
{
    unsigned n = 0;
    while (!(x & 0x80000000u)) {
        x <<= 1;
        n++;
    }
    return n;
}
static unsigned divlu(unsigned u1, unsigned u0, unsigned v, unsigned *r)
{
    unsigned b = 65536;
    unsigned s, vn1, vn0, un32, un10, un1, un0, q1, q0, rhat, un21;
    s = nlz(v);
    v = v << s;
    vn1 = v >> 16;
    vn0 = v & 0xffff;
    un32 = u1 << s;
    if (s != 0)
        un32 = un32 | (u0 >> (32 - s));
    un10 = u0 << s;
    un1 = un10 >> 16;
    un0 = un10 & 0xffff;
    q1 = un32 / vn1;
    rhat = un32 - q1 * vn1;
    while (q1 >= b || q1 * vn0 > b * rhat + un1) {
        q1 = q1 - 1;
        rhat = rhat + vn1;
        if (rhat >= b)
            break;
    }
    un21 = un32 * b + un1 - q1 * v;
    q0 = un21 / vn1;
    rhat = un21 - q0 * vn1;
    while (q0 >= b || q0 * vn0 > b * rhat + un0) {
        q0 = q0 - 1;
        rhat = rhat + vn1;
        if (rhat >= b)
            break;
    }
    *r = (un21 * b + un0 - q0 * v) >> s;
    return q1 * b + q0;
}
unsigned long long __b32_udivmoddi4(unsigned long long n, unsigned long long d, unsigned long long *rem)
{
    unsigned long long q;
    unsigned r;
    if (d >> 32 == 0) {
        unsigned vl = (unsigned)d;
        unsigned uh = (unsigned)(n >> 32);
        unsigned ul = (unsigned)n;
        if (uh < vl) {
            q = divlu(uh, ul, vl, &r);
        } else {
            unsigned qh = uh / vl;
            unsigned k = uh - qh * vl;
            unsigned ql = divlu(k, ul, vl, &r);
            q = ((unsigned long long)qh << 32) | ql;
        }
    } else {
        unsigned n1 = nlz((unsigned)(d >> 32));
        unsigned v1 = (unsigned)((d << n1) >> 32);
        unsigned long long w = n >> 1;
        unsigned long long q1 = divlu((unsigned)(w >> 32), (unsigned)w, v1, &r);
        q = (q1 << n1) >> 31;
        if (q != 0)
            q = q - 1;
        if (n - q * d >= d)
            q = q + 1;
    }
    *rem = n - q * d;
    return q;
}
unsigned long long __b32_udivdi3(unsigned long long a, unsigned long long b)
{
    unsigned long long r;
    return __b32_udivmoddi4(a, b, &r);
}
unsigned long long __b32_umoddi3(unsigned long long a, unsigned long long b)
{
    unsigned long long r;
    __b32_udivmoddi4(a, b, &r);
    return r;
}
long long __b32_divdi3(long long a, long long b)
{
    unsigned long long ua = a, ub = b, q;
    int neg = 0;
    if (a < 0) { ua = -ua; neg = !neg; }
    if (b < 0) { ub = -ub; neg = !neg; }
    q = __b32_udivdi3(ua, ub);
    return neg ? -q : q;
}
long long __b32_moddi3(long long a, long long b)
{
    unsigned long long ua = a, ub = b, r;
    if (a < 0) ua = -ua;
    if (b < 0) ub = -ub;
    r = __b32_umoddi3(ua, ub);
    return a < 0 ? -r : r;
}
