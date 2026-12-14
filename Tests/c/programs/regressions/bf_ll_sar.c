#include <stdio.h>
struct L { long long c:40; long long e:40; unsigned long long u:40; };
int main(void) {
    struct L s;
    s.c = -1; s.e = -1000; s.u = 0xFFFFFFFFFFULL;
    printf("%lld %lld\n", s.c >> 3, s.e >> 2);
    printf("%llu %llu\n", s.u >> 3, s.u << 3);
    { long long k = s.c; printf("%lld\n", k >> 3); }
    return 0;
}
