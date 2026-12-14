int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void p64(unsigned long long v) { unsigned char *b = (unsigned char *)&v; int i; for (i = 7; i >= 0; i--) { putchar("0123456789abcdef"[b[i] >> 4]); putchar("0123456789abcdef"[b[i] & 15]); } putchar(10); }
int main(void) {
    int i = -7;
    unsigned ui = 0xFFFFFFF0u;
    char ch = -2;
    unsigned short us = 65000;
    long long a = i, b = ui, c = ch, d = us;
    unsigned long long e = i;
    long long big = 0x1234567887654321LL;
    int t;
    char tc;
    short ts;
    _Bool tb;
    p64(a); p64(b); p64(c); p64(d); p64(e);
    t = big; pr(t);
    tc = big; pr(tc);
    ts = big; pr(ts);
    tb = big; pr(tb);
    tb = 0x100000000LL; pr(tb);
    tb = 0LL; pr(tb);
    pr((int)big); pr((unsigned char)big); pr((short)(big - 0x4321)); pr((_Bool)(big & 0xFFFFFFFF00000000LL));
    p64(ui + a); p64(i + 1ULL); p64(ui + 0LL);
    pr(ui + a > 0); pr(i < 0ULL); pr(i < 0LL);
    p64(i ? big : 0); p64(1 ? i : 1ULL); p64(0 ? big : ui);
    p64((long long)ui); p64((unsigned long long)i); p64((long long)(unsigned char)200);
    return 0;
}
