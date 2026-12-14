#include "common.h"
int shared = 7;
void pr(int v) { if (v < 0) { putchar(45); v = -v; } if (v >= 10) pr(v / 10); putchar(48 + v % 10); }
int main(void) {
    pr(bump(3)); putchar(10);
    pr(shared); putchar(10);
    shared = 100;
    pr(bump(-1)); putchar(10);
    return shared & 0x7f;
}
