#include "inc/pr.h"
#define f(a) a*g
#define g(a) f(a)
#define ID(x) x
#define APPLY(m, x) m(x)
#define TWICE(x) (2 * (x))
#define EMPTY
#define LPAREN (
#define DEFER(m) m EMPTY
static int h(int x) { return x + 100; }
int main(void) {
    int g = 3;
    pr(f(2)(9));
    pr(APPLY(TWICE, 5));
    pr(APPLY(ID, APPLY(TWICE, 7)));
    pr(DEFER(h)(1));
    pr(TWICE(TWICE(TWICE(1))));
    pr(ID(
        1 +
        2
    ));
    return g;
}
