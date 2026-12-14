int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
int sum(int n, ...) {
    __builtin_va_list ap;
    int s = 0;
    __builtin_va_start(ap, n);
    while (n--) s += __builtin_va_arg(ap, int);
    __builtin_va_end(ap);
    return s;
}
int main(void) {
    pr(sum(0)); pr(sum(1, 5)); pr(sum(3, 1, 2, 3)); pr(sum(4, 10, 20, 30, 40));
    pr(sum(10, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10)); pr(sum(2, -5, 3));
    return sum(2, 20, 22);
}
