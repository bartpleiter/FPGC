int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void p64(unsigned long long v) { unsigned char *b = (unsigned char *)&v; int i; for (i = 7; i >= 0; i--) { putchar("0123456789abcdef"[b[i] >> 4]); putchar("0123456789abcdef"[b[i] & 15]); } putchar(10); }
int main(void) {
    long long a = 123456789, b = -987654321, c;
    unsigned long long u = 0xFFFFFFFFFFFFFFFFULL, v = 0x123456789ABCDEFULL;
    int i;
    p64(a * b); p64(a * a); p64(b * b); p64(u * u); p64(u * v); p64(v * v); p64(v * 0x100000000ULL);
    p64(a * 3); p64(-7 * b); p64((long long)0xFFFFFFFFu * 0xFFFFFFFFu); p64(0xFFFFFFFFULL * 0xFFFFFFFFULL);
    c = 1;
    for (i = 0; i < 20; i++) c *= 3;
    p64(c);
    u = 1;
    for (i = 1; i <= 25; i++) u *= i;
    p64(u);
    c = -5; c *= c; c *= -c; p64(c);
    return 0;
}
