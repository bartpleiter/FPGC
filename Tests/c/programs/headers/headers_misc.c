#include <stdbool.h>
#include <iso646.h>
#include <stdarg.h>
#include "inc/pr.h"
static int sum(int n, ...) {
    va_list ap, copy;
    int s = 0, i, again = 0;
    va_start(ap, n);
    va_copy(copy, ap);
    for (i = 0; i < n; i++) s += va_arg(ap, int);
    for (i = 0; i < n; i++) again += va_arg(copy, int);
    va_end(copy);
    va_end(ap);
    return s * 1000 + again;
}
static bool odd(int x) { return x bitand 1; }
int main(void) {
    bool t = true, f = false, b = 7;
    int x = 6;
    pr(t); pr(f); pr(b); pr(sizeof(bool)); pr(__bool_true_false_are_defined);
    pr(odd(3) and not odd(4)); pr(odd(2) or odd(5)); pr(x xor 3); pr(compl 0); pr(x not_eq 6);
    x and_eq 3; pr(x); x or_eq 8; pr(x); x xor_eq 1; pr(x); pr(x bitor 16);
    pr(sum(3, 1, 2, 3)); pr(sum(0)); pr(sum(5, 10, 20, 30, 40, 50));
    return true + true;
}
