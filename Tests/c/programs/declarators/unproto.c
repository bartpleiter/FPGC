int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
int sum3();
int noargs();
int (*fp)();
int sum3(int a, int b, int c) { return a + b * 10 + c * 100; }
int noargs() { return 7; }
int widen(int c) { return c + 1000; }
int main() {
    char ch = 5;
    short sh = -3;
    int (*w)() = widen;
    pr(sum3(1, 2, 3)); pr(noargs());
    fp = sum3;
    pr(fp(4, 5, 6));
    pr(w(ch)); pr(w(sh));
    return noargs();
}
