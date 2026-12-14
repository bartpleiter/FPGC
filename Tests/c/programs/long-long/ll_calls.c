int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void p64(unsigned long long v) { unsigned char *b = (unsigned char *)&v; int i; for (i = 7; i >= 0; i--) { putchar("0123456789abcdef"[b[i] >> 4]); putchar("0123456789abcdef"[b[i] & 15]); } putchar(10); }
long long add(long long x, long long y) { return x + y; }
unsigned long long pick(int a, int b, int c, unsigned long long d) { return a + b + c + d; }
long long many(long long a, int b, long long c, long long d, int e, long long f) { return a - b + c - d + e - f; }
long long neg(long long x) { return -x; }
long long sum_to(long long n) { return n <= 0 ? 0 : n + sum_to(n - 1); }
int low(long long x) { return (int)x; }
struct S { char c; long long v; int k; };
struct S make(long long v) { struct S s; s.c = 1; s.v = v; s.k = 3; return s; }
long long field(struct S s) { return s.v + s.k; }
void fill(long long *p, int n, long long v) { int i; for (i = 0; i < n; i++) p[i] = v + i; }
int main(void) {
    long long arr[4];
    struct S s;
    long long (*fp)(long long, long long) = add;
    p64(add(0xFFFFFFFFLL, 1)); p64(pick(1, 2, 3, 0x100000000ULL)); p64(many(0x500000000LL, 1, 2, 3, 4, 0x100000000LL));
    p64(neg(0x7FFFFFFFFFFFFFFFLL)); p64(sum_to(100)); pr(low(0x1234500000007LL));
    s = make(0x99999999999LL);
    pr(sizeof s); p64(s.v); p64(field(s)); p64(make(-1).v);
    fill(arr, 4, 0xFFFFFFFELL);
    p64(arr[0]); p64(arr[3]); p64(fp(arr[1], arr[2]));
    return 0;
}
