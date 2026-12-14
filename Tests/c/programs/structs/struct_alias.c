int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct P { int x, y; };
struct P g;
struct P bump(struct P p) { p.x++; p.y += g.x; return p; }
struct P readg(struct P p) { g.x = 100; return p; }
struct P *gp(void) { return &g; }
int main(void) {
    struct P a, arr[3];
    a.x = 1; a.y = 2; g.x = 10; g.y = 20;
    a = bump(a);
    pr(a.x); pr(a.y);
    g = bump(g);
    pr(g.x); pr(g.y);
    a = readg(g);
    pr(a.x); pr(g.x);
    arr[0] = a; arr[1] = bump(arr[0]); arr[2] = bump(bump(arr[1]));
    pr(arr[2].x); pr(arr[2].y);
    *gp() = bump(*gp());
    pr(g.x); pr(gp()->y);
    return arr[1].x;
}
