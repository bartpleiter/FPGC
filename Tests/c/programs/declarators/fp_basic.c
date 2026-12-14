int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
int twice(int x) { return 2 * x; }
int square(int x) { return x * x; }
int apply(int (*f)(int), int x) { return f(x); }
int (*choose(int k))(int) { return k ? square : twice; }
void hello(void) { putchar(104); putchar(10); }
int main(void) {
    int (*fp)(int) = twice;
    int (*fq)(int) = &square;
    void (*fv)(void) = hello;
    int (*none)(int) = 0;
    pr(fp(5)); pr((*fp)(6)); pr((**fp)(7)); pr(fq(8)); pr((&square)(3));
    pr(apply(twice, 10)); pr(apply(&square, 10)); pr(apply(fq, 4));
    pr(choose(0)(9)); pr(choose(1)(9)); pr((*choose(1))(2));
    pr(fp == twice); pr(fp == fq); pr(fp != fq); pr(none == 0); pr(!none);
    fp = fq;
    pr(fp(11));
    fv(); (*fv)();
    if (fp) pr(1);
    return fp == &square;
}
