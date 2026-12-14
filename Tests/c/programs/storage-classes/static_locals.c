int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
int g = 5;
int counter(void) { static int n; n++; return n; }
int other(void) { static int n = 100; return n += 10; }
int *where(void) { static int *p = &g; static int k; k++; if (k == 2) p = &k; return p; }
char nth(int i) { static char *s = "static"; return s[i]; }
int fib(int n) { static int depth, most; int r; depth++; if (depth > most) most = depth; r = n < 2 ? n : fib(n - 1) + fib(n - 2); depth--; return n == -1 ? most : r; }
int table(int i) { static short t[5] = { 1, 1 }; int k; if (i < 2) return t[i]; for (k = 2; k <= i; k++) t[k] = t[k - 1] + t[k - 2]; return t[i]; }
int main(void) {
    int i, s = 0;
    for (i = 0; i < 4; i++) s = s * 10 + counter();
    pr(s); pr(other()); pr(other()); pr(counter());
    pr(*where()); pr(*where()); pr(*where());
    for (i = 0; i < 6; i++) putchar(nth(i));
    putchar(10);
    pr(fib(10)); pr(fib(-1)); pr(table(4)); pr(table(1));
    {
        static int inner = 7;
        { static int inner = 8; pr(inner); }
        pr(inner);
    }
    return counter();
}
