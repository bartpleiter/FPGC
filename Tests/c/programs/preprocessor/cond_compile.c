#include "inc/pr.h"
#define USE_FAST
#define LEVEL_2
#ifdef USE_FAST
static int sum(int n) { return n * (n + 1) / 2; }
#else
static int sum(int n) { int s = 0; while (n) s += n--; return s; }
#endif
#ifndef USE_SLOW
static int twice(int x) { return x + x; }
#endif
#ifdef LEVEL_1
#error not this level
#elif_is_skipped_here
#endif
int main(void) {
    pr(sum(100));
    pr(twice(21));
#ifdef LEVEL_2
    pr(2);
#ifdef USE_SLOW
    pr(-1);
#else
    pr(3);
#endif
#endif
#undef USE_FAST
#ifdef USE_FAST
    pr(-2);
#endif
    return 0;
}
