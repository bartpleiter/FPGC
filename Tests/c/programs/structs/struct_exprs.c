int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct P { int x; int y; };
int main(void) {
    struct P a, b, c;
    int t = 1;
    a.x = 1; a.y = 2; b.x = 10; b.y = 20;
    pr((t ? a : b).y); pr((!t ? a : b).x);
    pr((t, b).x);
    pr((c = a).y);
    c = t > 0 ? b : a;
    pr(c.x + c.y);
    pr(&a.y - &a.x); pr((char *)&b.y - (char *)&b);
    {
        struct P *pp = &c;
        int *ip = &pp->y;
        *ip = 77;
        pr(c.y);
        pr(&pp->x == &c.x);
    }
    return c.y;
}
