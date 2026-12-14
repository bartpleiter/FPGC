int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void p64(unsigned long long v) { unsigned char *b = (unsigned char *)&v; int i; for (i = 7; i >= 0; i--) { putchar("0123456789abcdef"[b[i] >> 4]); putchar("0123456789abcdef"[b[i] & 15]); } putchar(10); }
int main(void) {
    long long a = 0x123456789LL, b = -5, c;
    unsigned long long u = 0xFFFFFFFF00000001ULL, v = 18446744073709551615u;
    long long big = 9223372036854775807LL;
    c = a + b; p64(c);
    c = a - 0x100000000LL; p64(c);
    p64(-a); p64(~a); p64(a & 0xF0F0F0F0F0LL); p64(a | b); p64(a ^ u);
    p64(u + 1); p64(u - 2); p64(v + v);
    p64((unsigned long long)big + 1); p64(-big - 1);
    c = a; c += 0xFFFFFFFFLL; p64(c); c -= a; p64(c); c &= 0xFF00FF00FF00FFLL; p64(c); c |= 1; p64(c); c ^= -1; p64(c);
    c++; p64(c); ++c; p64(c); c--; p64(c); p64(c++); p64(c--); p64(--c);
    pr(a == 0x123456789LL); pr(a != b); pr(a < b); pr(b < a); pr(a <= a); pr(a > 0x123456788LL); pr(b >= -5);
    pr(u > 1); pr(u < v); pr(u >= 0xFFFFFFFF00000001ULL); pr(-1LL < 0); pr(-1LL < 0ULL);
    pr(0x100000000LL > 0xFFFFFFFFLL); pr(0x100000000LL == 0x200000000LL); pr((long long)0x80000000u > 0);
    return 0;
}
