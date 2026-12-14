#include "common.h"
void pr(int v) { if (v < 0) { putchar(45); v = -v; } if (v >= 10) pr(v / 10); putchar(48 + v % 10); }
int main(void) {
    struct Vec a = mk(1, 2), b = mk(30, 40);
    struct Vec c = add(a, b);
    pr(c.x); putchar(32); pr(c.y); putchar(32); putchar(c.tag); putchar(10);
    return c.x + c.y;
}
