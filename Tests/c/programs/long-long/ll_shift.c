int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void p64(unsigned long long v) { unsigned char *b = (unsigned char *)&v; int i; for (i = 7; i >= 0; i--) { putchar("0123456789abcdef"[b[i] >> 4]); putchar("0123456789abcdef"[b[i] & 15]); } putchar(10); }
int main(void) {
    unsigned long long u = 0x8123456789ABCDEFULL;
    long long s = -0x123456789ABCDEFLL, t;
    int n;
    p64(u << 0); p64(u << 1); p64(u << 31); p64(u << 32); p64(u << 33); p64(u << 63);
    p64(u >> 0); p64(u >> 1); p64(u >> 31); p64(u >> 32); p64(u >> 33); p64(u >> 63);
    p64(s >> 0); p64(s >> 4); p64(s >> 32); p64(s >> 40); p64(s >> 63);
    for (n = 0; n < 64; n += 7) { p64(u << n); p64(u >> n); p64(s >> n); }
    t = 1; t <<= 40; p64(t); t >>= 39; p64(t);
    u >>= 60; p64(u);
    p64(1ULL << 63); p64((long long)1 << 62);
    n = 36;
    p64(0xABCDULL << n); p64((0xABCDULL << n) >> (n - 4));
    pr((int)(s >> 60)); pr(sizeof(u << 1)); pr(sizeof(1 << 1LL));
    return 0;
}
