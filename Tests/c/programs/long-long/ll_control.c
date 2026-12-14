int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void p64(unsigned long long v) { unsigned char *b = (unsigned char *)&v; int i; for (i = 7; i >= 0; i--) { putchar("0123456789abcdef"[b[i] >> 4]); putchar("0123456789abcdef"[b[i] & 15]); } putchar(10); }
int kind(long long v) {
    switch (v) {
    case 0x100000000LL: return 1;
    case -1: return 2;
    case 0xFFFFFFFF: return 3;
    case 1LL << 62: return 4;
    default: return 0;
    }
}
int main(void) {
    long long big = 0x100000000LL, zero = 0;
    unsigned long long n = 0x300000000ULL;
    int count = 0;
    if (big) pr(1);
    if (zero) pr(2); else pr(3);
    pr(!big); pr(!zero); pr(big && zero); pr(big || zero); pr(zero || big);
    pr(big ? 5 : 6); pr(zero ? 5 : 6);
    while (n) { n -= 0x100000000ULL; count++; }
    pr(count);
    for (n = 0; n < 0x500000000ULL; n += 0x100000000ULL) count++;
    pr(count);
    do count--; while (big -= 0x80000000LL);
    pr(count);
    pr(kind(0x100000000LL)); pr(kind(-1)); pr(kind(0xFFFFFFFFLL)); pr(kind(0x4000000000000000LL)); pr(kind(5)); pr(kind(0x1FFFFFFFFLL));
    return 0;
}
