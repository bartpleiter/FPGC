int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct P { int x, y; };
struct C { char a, b, c; };
struct Big { int v[12]; short tail; };
int sum(struct P p) { return p.x + p.y; }
int clobber(struct P p) { p.x = 1000; p.y = 2000; return p.x + p.y; }
int csum(struct C c) { return c.a * 100 + c.b * 10 + c.c; }
int bsum(struct Big b) { int s = b.tail, i; for (i = 0; i < 12; i++) s += b.v[i]; b.v[0] = -1; return s; }
int mixed(int a, struct P p, char c, struct C q, int d) { return a + p.x * p.y + c + csum(q) + d; }
int six(int a, int b, int c, int d, struct P p, struct C q) { return a + b + c + d + p.y + q.c; }
int main(void) {
    struct P p; struct C c; struct Big big; int i;
    p.x = 3; p.y = 4; c.a = 1; c.b = 2; c.c = 3;
    for (i = 0; i < 12; i++) big.v[i] = i;
    big.tail = 100;
    pr(sum(p)); pr(clobber(p)); pr(p.x); pr(csum(c)); pr(bsum(big)); pr(big.v[0]);
    pr(mixed(1, p, 5, c, 7)); pr(six(1, 2, 3, 4, p, c));
    return sum(p);
}
