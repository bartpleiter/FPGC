int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
static inline int sq(int x) { return x * x; }
static inline int twice(register int x) { return x + x; }
int sum(register int n) {
    register int s = 0;
    auto int i;
    for (i = 1; i <= n; i++) s += i;
    return s;
}
int main(void) {
    auto int a = 3;
    register unsigned char c = 250;
    register int k;
    c += 10;
    k = sq(a) + twice(a);
    pr(k); pr(c); pr(sum(10));
    return k;
}
