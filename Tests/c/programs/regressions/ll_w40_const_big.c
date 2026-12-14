#include <stdio.h>
struct S { long long c : 40; };
int main(void) {
    struct S s;
    long long a, b;
    s.c = -12345;
    a = 1000000000000LL + s.c; b = s.c + 1000000000000LL;
    printf("%lld %lld\n", a, b);
    return 0;
}
