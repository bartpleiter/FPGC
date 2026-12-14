int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
void add(int n, int *restrict out, const int *restrict a, const int *restrict b) { int i; for (i = 0; i < n; i++) out[i] = a[i] + b[i]; }
int first(const int a[const 3]) { return a[0]; }
int last(int a[static 3]) { return a[2]; }
int main(void) {
    int a[3] = { 1, 2, 3 }, b[3] = { 10, 20, 30 }, o[3];
    char *restrict p = 0;
    int *restrict const q = a;
    add(3, o, a, b);
    pr(o[0] + o[1] + o[2]); pr(first(b)); pr(last(o)); pr(*q);
    pr(p == 0);
    return 0;
}
