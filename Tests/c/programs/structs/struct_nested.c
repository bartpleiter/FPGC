int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct Inner { short a; char b; };
struct Mid { int k; struct Inner in[2]; union { int i; struct Inner s; } u; };
struct Outer { char tag; struct Mid m; struct Mid *pm; };
int main(void) {
    struct Outer o;
    struct Mid m2;
    o.tag = 1;
    o.m.k = 10;
    o.m.in[1].a = 300;
    o.m.in[1].b = -7;
    o.m.u.i = 0;
    o.m.u.s.a = 9;
    o.pm = &m2;
    o.pm->in[0] = o.m.in[1];
    m2.u.i = 0;
    m2.u.s.b = 1;
    pr(o.m.in[1].a + o.m.in[1].b); pr(o.m.u.i == 9); pr(m2.in[0].a); pr(m2.u.i);
    pr(sizeof(struct Inner)); pr(sizeof(struct Mid)); pr(sizeof(struct Outer));
    pr(o.pm->in[0].b);
    return o.m.k + o.tag;
}
