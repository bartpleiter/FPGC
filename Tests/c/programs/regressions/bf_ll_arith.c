#include <stdio.h>
struct L { unsigned long long a:33; unsigned long long b:40; long long c:40; long long d:50; };
struct M { int k; long long c:40; unsigned long long u:64; };
int main(void) {
    struct L s;
    struct M m;
    unsigned long long t;
    int r;
    s.a = 0x1FFFFFFFFULL; s.b = 0xFFFFFFFFFFULL; s.c = -1; s.d = 123456789012345LL;
    printf("%llu %llu %lld %lld\n", s.a * s.a, s.b << 3, s.c * s.c, s.d * 2);
    printf("%lld %lld %d\n", s.c >> 3, s.c / 7, s.c < 0);
    printf("%llu %llu\n", s.a + s.b, s.b - s.a);
    s.a++; printf("a++ %llu\n", s.a);
    s.a = 0x1FFFFFFFFULL; ++s.a; printf("++a %llu\n", s.a);
    s.c = 0x7FFFFFFFFFLL; s.c++; printf("c++ %lld\n", s.c);
    s.c = -(s.c); printf("neg %lld\n", s.c);
    t = ~s.b; printf("not %llu\n", t);
    r = (int)s.b; printf("int %d\n", r);
    r = s.c == -0x8000000000LL; printf("eq %d\n", r);
    m.k = 3; m.c = -5; m.u = 0xFFFFFFFFFFFFFFFFULL;
    printf("%d %lld %llu %llu\n", m.k, m.c * 3, m.u + 1, m.u * m.u);
    m.u >>= 60; printf("%llu\n", m.u);
    m.c -= 0x7F0000000LL; printf("%lld\n", m.c);
    return 0;
}
