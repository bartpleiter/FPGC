int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct P { int x, y; };
struct C { const int id; int val; };
const struct P origin = { 1, 2 };
int dist(const struct P *p) { return p->x * p->x + p->y * p->y; }
int main(void) {
    struct P q = origin;
    const struct P r = { 3, 4 };
    struct C c = { 5, 6 };
    const struct P *pp = &r;
    struct P copy;
    q.x += 10;
    c.val = 60;
    copy = r;
    copy.y = 40;
    pr(q.x); pr(origin.x); pr(dist(&r)); pr(pp->y); pr(c.id + c.val); pr(copy.y); pr(dist(&origin));
    return 0;
}
