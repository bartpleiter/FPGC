int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
long long first;
int many(int a, int b, int c, int d, int e, ...) {
    __builtin_va_list ap;
    int s = a + 2 * b + 3 * c + 4 * d + 5 * e, k;
    __builtin_va_start(ap, e);
    k = __builtin_va_arg(ap, int);
    while (k) { s += k; k = __builtin_va_arg(ap, int); }
    __builtin_va_end(ap);
    return s;
}
int mixed(int a, long long b, char c, ...) {
    __builtin_va_list ap;
    long long t;
    __builtin_va_start(ap, c);
    t = __builtin_va_arg(ap, long long);
    first = t;
    __builtin_va_end(ap);
    return a + (int)(b - 0x100000000LL) + c + (int)t;
}
int main(void) {
    pr(many(1, 2, 3, 4, 5, 0)); pr(many(1, 1, 1, 1, 1, 10, 20, 30, 0));
    pr(mixed(1, 0x100000002LL, 3, 0x500000004LL)); pr((int)(first - 4 == 0x500000000LL));
    return 0;
}
