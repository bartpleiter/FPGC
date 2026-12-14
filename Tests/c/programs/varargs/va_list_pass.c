int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
int vsum(int n, __builtin_va_list ap) { int s = 0; while (n--) s += __builtin_va_arg(ap, int); return s; }
int sum(int n, ...) { __builtin_va_list ap; int s; __builtin_va_start(ap, n); s = vsum(n, ap); __builtin_va_end(ap); return s; }
int twice(int n, ...) {
    __builtin_va_list ap, aq;
    int a = 0, b = 0, i;
    __builtin_va_start(ap, n);
    __builtin_va_copy(aq, ap);
    for (i = 0; i < n; i++) a += __builtin_va_arg(ap, int);
    for (i = 0; i < n; i++) b += 10 * __builtin_va_arg(aq, int);
    __builtin_va_end(aq);
    __builtin_va_end(ap);
    return a + b;
}
int maxof(int n, ...);
int (*fp)(int, ...) = maxof;
int maxof(int n, ...) { __builtin_va_list ap; int m, v; __builtin_va_start(ap, n); m = __builtin_va_arg(ap, int); while (--n) { v = __builtin_va_arg(ap, int); if (v > m) m = v; } __builtin_va_end(ap); return m; }
int main(void) {
    int (*local)(int, ...) = sum;
    pr(sum(3, 4, 5, 6)); pr(twice(4, 1, 2, 3, 4)); pr(fp(5, 3, 9, -2, 7, 1)); pr(local(2, 100, 1)); pr((*fp)(1, -4));
    pr(sizeof(__builtin_va_list));
    return 0;
}
