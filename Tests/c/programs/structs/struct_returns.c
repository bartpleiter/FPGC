int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct P { int x, y; };
struct S3 { char c[3]; };
struct Big { int v[10]; };
struct P g;
struct P make(int x, int y) { struct P p; p.x = x; p.y = y; return p; }
struct P swap(struct P p) { int t = p.x; p.x = p.y; p.y = t; return p; }
struct P getg(void) { return g; }
struct S3 abc(void) { struct S3 s; s.c[0] = 97; s.c[1] = 98; s.c[2] = 99; return s; }
struct Big fill(int k) { struct Big b; int i; for (i = 0; i < 10; i++) b.v[i] = i * k; return b; }
int main(void) {
    struct P a, b;
    struct Big bb;
    g.x = 7; g.y = 8;
    a = make(1, 2);
    b = swap(a);
    pr(a.x); pr(a.y); pr(b.x); pr(b.y);
    pr(make(5, 6).y); pr(swap(make(5, 6)).y); pr(getg().x + getg().y);
    a = swap(a);
    pr(a.x * 10 + a.y);
    pr(abc().c[1]); pr(sizeof(abc()));
    bb = fill(3);
    pr(bb.v[9]); pr(fill(4).v[5]);
    make(0, 0);
    pr((a.x > 1 ? make(10, 11) : getg()).y);
    return swap(make(3, 9)).x;
}
