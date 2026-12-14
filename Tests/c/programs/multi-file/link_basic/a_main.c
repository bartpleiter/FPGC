#include "common.h"
int counter = 5;
static void prs(const char *s) { while (*s) putchar(*s++); putchar(10); }
int main(void) {
    struct Acc a = { 0, 0 };
    int i;
    for (i = 0; i < 4; i++) acc_add(&a, table[i]);
    pr(a.sum); pr(a.n); pr(acc_mean(a)); pr(counter);
    prs(greeting());
    return counter;
}
