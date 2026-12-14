int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void p64(unsigned long long v) { unsigned char *b = (unsigned char *)&v; int i; for (i = 7; i >= 0; i--) { putchar("0123456789abcdef"[b[i] >> 4]); putchar("0123456789abcdef"[b[i] & 15]); } putchar(10); }
void pdec(unsigned long long v) { char b[24]; int n = 0; do { b[n++] = 48 + (int)(v % 10); v /= 10; } while (v); while (n) putchar(b[--n]); putchar(10); }
void psdec(long long v) { if (v < 0) { putchar(45); pdec(-(unsigned long long)v); } else pdec(v); }
int main(void) {
    long long a = 1000000000000LL, b = -7, c;
    unsigned long long u = 0xFFFFFFFFFFFFFFFFULL, big = 0x8000000000000001ULL;
    pdec(u); psdec(-9223372036854775807LL - 1); psdec(a); pdec(0);
    psdec(a / b); psdec(a % b); psdec(-a / 7); psdec(-a % 7); psdec(-a / -7); psdec(-a % -7);
    pdec(u / 3); pdec(u % 3); pdec(u / big); pdec(u % big); pdec(big / u); pdec(big % u);
    pdec(u / 0x100000000ULL); pdec(u % 0x100000000ULL); pdec(u / 1); pdec(12345 / u);
    psdec(a / 1000); psdec(a % 999); psdec(7 / a); psdec((long long)-1 / 2);
    c = a; c /= 37; psdec(c); c %= 1000; psdec(c);
    u /= 10; pdec(u); u %= 1000000007ULL; pdec(u);
    pr((int)(a / 1000000)); pr((int)(a % 7));
    return 0;
}
