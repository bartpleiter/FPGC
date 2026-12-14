int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void p64(unsigned long long v) { unsigned char *b = (unsigned char *)&v; int i; for (i = 7; i >= 0; i--) { putchar("0123456789abcdef"[b[i] >> 4]); putchar("0123456789abcdef"[b[i] & 15]); } putchar(10); }
typedef long long i64;
typedef unsigned long long u64;
int main(void) {
    long long int a = -1;
    signed long long b = -2;
    long signed long c = -3;
    unsigned long long int d = 4;
    long long unsigned e = 5;
    long int long f = 6;
    i64 g = -7;
    u64 h = 8;
    pr(sizeof a + sizeof b + sizeof c + sizeof d + sizeof e + sizeof f + sizeof g + sizeof h);
    p64(a + b + c); p64(d + e + f); p64(g + h);
    pr(sizeof 1LL); pr(sizeof 0x100000000); pr(sizeof 4294967296); pr(sizeof 2147483648); pr(sizeof 0xFFFFFFFF); pr(sizeof 1ULL); pr(sizeof 1llu);
    pr(0x8000000000000000 > 0); pr(-0x8000000000000000 > 0); pr(-4294967296 < 0);
    p64(0x7FFFFFFFFFFFFFFF); p64(0777777777777777777777); p64(18446744073709551615ULL);
    return 0;
}
