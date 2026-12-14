/* 6.7.8p11, 6.3.1.4: static initializers converted to each object's type, integer and floating */
#include <stdio.h>
float f1 = 16777217;
double d1 = 1 << 20;
long long ll1 = 10000000000LL;
long long ll2 = 1e10;
unsigned u1 = -1;
struct { double d; } s1 = { 3 };
float fa[2] = { 1.5, 2.25 };
_Bool b1 = 0.5;
char c1 = 66.0;
unsigned char uc2 = -1;
int z1 = sizeof(int[3]) / sizeof(int);
int main(void) {
    printf("%g %g %lld %lld %u\n", (double)f1, d1, ll1, ll2, u1);
    printf("%g %d %g %g %d %d %d\n", s1.d, (int)b1, (double)fa[0], (double)fa[1], c1, uc2, z1);
    return 0;
}
