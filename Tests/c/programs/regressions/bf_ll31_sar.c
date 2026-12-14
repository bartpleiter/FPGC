#include <stdio.h>
struct W { long long c : 31; };
struct V { long long d : 20; unsigned long long e : 7; };
int main(void) {
    struct W s; struct V v;
    s.c = -1000;
    printf("%lld\n", (long long)(s.c >> 1));
    v.d = -70000; v.e = 100;
    printf("%lld %lld\n", (long long)(v.d >> 3), (long long)(v.d * 2));
    return 0;
}
