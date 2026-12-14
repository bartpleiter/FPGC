int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
int add(int, int);
int apply(int f(int), int x) { return f(x) + f(f(x)); }
int twice(int x);
typedef int F(int);
F sq, neg;
F *table[2] = { sq, neg };
int sq(int x) { return x * x; }
int neg(int x) { return -x; }
int twice(int x) { return x * 2; }
int add(int a, int b) { return a + b; }
int run(F *f, int (*g)(int, int), int v) { return g(f(v), v); }
int main(void) {
    pr(apply(twice, 3)); pr(apply(sq, 2)); pr(apply(neg, 5));
    pr(table[0](9) + table[1](4)); pr(run(sq, add, 6)); pr(run(neg, add, 6));
    return add(20, 22);
}
