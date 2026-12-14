int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void p64(unsigned long long v) { unsigned char *b = (unsigned char *)&v; int i; for (i = 7; i >= 0; i--) { putchar("0123456789abcdef"[b[i] >> 4]); putchar("0123456789abcdef"[b[i] & 15]); } putchar(10); }
long long g1 = 0x123456789ABCDEFLL;
unsigned long long g2 = -1;
long long g3 = 1LL << 40;
long long g4 = (0x100000000LL * 3) / 2 + 7 % 5;
long long g5 = -9223372036854775807LL - 1;
long long arr[3] = { 1, -1, 0x7FFFFFFFFFFFFFFFLL };
int small = (int)0x100000005LL;
unsigned long long mixed = 4294967296u * 2;
struct P { char c; long long x; short s; long long y; } gp = { 1, 2, 3, 4 };
long long *ptr = &arr[2];
int sz[sizeof(long long) + (0x100000000LL > 0)];
int main(void) {
    p64(g1); p64(g2); p64(g3); p64(g4); p64(g5);
    p64(arr[0]); p64(arr[1]); p64(arr[2]); pr(small); p64(mixed);
    pr(sizeof gp); pr(sizeof(long long)); pr(sizeof(unsigned long long int)); pr(sizeof sz / sizeof sz[0]);
    p64(gp.x); p64(gp.y); pr(gp.s); p64(*ptr);
    g1 = g1 - 0x23456789ABCDEFLL;
    p64(g1);
    return 0;
}
