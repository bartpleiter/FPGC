int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct V { int a; short b; char c; };
struct V add(struct V p, struct V q) { struct V r; r.a = p.a + q.a; r.b = p.b + q.b; r.c = p.c + q.c; return r; }
struct V power(struct V v, int n) { if (n == 0) { struct V z; z.a = 0; z.b = 0; z.c = 0; return z; } return add(v, power(v, n - 1)); }
struct V twice(struct V v) { return add(v, v); }
int fib_pair(struct V v, int n) { if (n == 0) return v.a; { struct V w; w.a = v.a + v.b; w.b = v.a; w.c = 0; return fib_pair(w, n - 1); } }
int main(void) {
    struct V v, r;
    v.a = 3; v.b = -2; v.c = 1;
    r = power(v, 5);
    pr(r.a); pr(r.b); pr(r.c);
    r = twice(twice(twice(v)));
    pr(r.a); pr(r.b);
    v.a = 0; v.b = 1;
    pr(fib_pair(v, 20));
    return power(v, 3).c;
}
