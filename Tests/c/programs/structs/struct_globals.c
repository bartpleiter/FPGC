int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct S { int a; char b; };
struct S gs;
struct S garr[3];
struct S *gp = &gs;
struct S *gq = &garr[2];
union { int i; short s; } gu;
int main(void) {
    gs.a = 5; gs.b = 6;
    garr[2].a = 40;
    gp->a += 1;
    gq->b = 9;
    gu.s = -1;
    pr(gs.a); pr(gp->b); pr(gq->a); pr(garr[2].b); pr(garr[0].a + garr[1].b);
    pr(gu.i); pr(sizeof garr); pr(sizeof gu);
    garr[1] = *gp;
    pr(garr[1].a);
    return gq - garr;
}
