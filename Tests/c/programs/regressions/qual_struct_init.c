#include <stdio.h>
/* C99 6.7.8p13: a struct or union object is initialized by an expression of compatible type; the
 * object's own qualifiers do not matter (6.7.3p9 makes const P and P compatible after unqualifying,
 * 6.5.16.1p1 for the value). lz4hc.c: `cParams_t const cParam = LZ4HC_getCLevelParams(cLevel);` */
typedef struct { int a, b; } P;
typedef union { int i; char c; } U;
static P get(int x) { P p = { x, x + 1 }; return p; }
static const P cget(int x) { P p = { x, -x }; return p; }
static int sum(P p) { return p.a + p.b; }
static const P gc = { 7, 8 };
static P gcopy(void) { return gc; }
int main(void) {
    P const c = get(3);
    const P d = get(5);
    volatile P v = d;
    const P e = cget(4);
    P f = e;
    const U u0 = { 9 };
    const U u1 = u0;
    U u2 = u1;
    P g;
    g = d;
    g = cget(2);
    {
        static const P s = { 1, 2 };
        const P t = s;
        printf("%d %d\n", t.a, t.b);
    }
    printf("%d %d %d %d %d %d %d %d %d %d %d %d %d\n", c.b, d.a, d.b, v.a, v.b, e.a, e.b, f.b, u1.i, u2.i,
           g.b, sum(d), gcopy().b);
    return 0;
}
