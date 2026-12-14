int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct B;
struct A { int x; struct B *b; };
struct B { int y; struct A *a; };
struct L;
struct L *lp;
struct L { int v; };
struct L lv;
int main(void) {
    struct A a; struct B b;
    a.x = 1; b.y = 2; a.b = &b; b.a = &a;
    pr(a.b->a->b->y); pr(b.a->x);
    lv.v = 5; lp = &lv;
    pr(lp->v);
    {
        struct A { char c; };
        struct A inner;
        inner.c = 65;
        pr(sizeof inner); pr(inner.c);
        {
            struct B;
            struct B { short s; } bb;
            bb.s = -4;
            pr(sizeof bb); pr(bb.s);
        }
        pr(sizeof(struct B));
    }
    pr(sizeof(struct A));
    return a.x + b.y;
}
