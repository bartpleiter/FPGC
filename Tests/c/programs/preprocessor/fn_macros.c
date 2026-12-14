#include "inc/pr.h"
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define CLAMP(x, lo, hi) MIN(MAX(x, lo), hi)
#define SWAP(t, a, b) do { t tmp_ = (a); (a) = (b); (b) = tmp_; } while (0)
#define SQ(x) ((x) * (x))
#define STR(x) #x
#define XSTR(x) STR(x)
#define CAT(a, b) a ## b
#define COUNT 3
#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))
#define SUM3(...) sum3(__VA_ARGS__)
#define CALL(f, ...) f(__VA_ARGS__)
static void prs(const char *s) { while (*s) putchar(*s++); putchar(10); }
static int sum3(int a, int b, int c) { return a + b + c; }
int CAT(val, ue) = 7;
int main(void) {
    int a = 3, b = 9, arr[] = { 5, 1, 4, 2 };
    int CAT(x, 1) = 11;
    SWAP(int, a, b);
    pr(a); pr(b);
    pr(MAX(a, b)); pr(MIN(a, b)); pr(CLAMP(42, 0, 10)); pr(CLAMP(-5, 0, 10));
    pr(SQ(a + 1));
    pr(ARRAY_LEN(arr));
    prs(STR(hello   world));
    prs(XSTR(COUNT));
    prs(STR(COUNT));
    prs(XSTR(MAX(1, 2)));
    pr(SUM3(1, 2, 3));
    pr(CALL(sum3, x1, value, COUNT));
    pr(CALL(MAX, 4, 8));
    return value + x1;
}
