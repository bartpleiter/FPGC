int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct Q { short a; int b; };
struct Q mk(int a, int b) { struct Q q; q.a = a; q.b = b; return q; }
struct Q comb(struct Q p1, struct Q p2, struct Q p3, struct Q p4, struct Q p5, int k, struct Q p6) {
    struct Q r;
    r.a = p1.a + p2.a + p3.a + p4.a + p5.a + p6.a + k;
    r.b = p1.b * p2.b - p3.b + p4.b - p5.b + p6.b;
    return r;
}
int main(void) {
    struct Q r = comb(mk(1, 2), mk(3, 4), mk(5, 6), mk(7, 8), mk(9, 10), 1000, mk(11, 12));
    pr(r.a); pr(r.b);
    r = comb(r, r, r, r, r, -1, r);
    pr(r.a); pr(r.b);
    return r.a & 255;
}
