#include <stdio.h>
int main(void) {
    float a = 16777216.0f;
    int i = 16777217;
    unsigned u = 4294967295u;
    long long ll = -5LL;
    float r1 = i;
    float r2 = u;
    float r3 = ll;
    printf("%.9g %.9g %.9g\n", (double)r1, (double)r2, (double)r3);
    printf("%d %u %lld\n", (int)(a + 1.0f), (unsigned)(a / 2.0f), (long long)(-a));
    return 0;
}
