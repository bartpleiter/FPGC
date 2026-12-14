#include <stdio.h>
int main(void) {
    float f = 0.1f;
    int i = 3;
    unsigned u = 7u;
    long long ll = 16777219LL;
    printf("m1 %.9g\n", (double)(f + 1));
    printf("m2 %.9g\n", (double)(f / 2));
    printf("m4 %.9g\n", (double)(u - f));
    printf("m5 %d %d\n", f == 0, f < 1);
    printf("m6 %.9g\n", (double)(ll * f));
    f += i; printf("m7 %.9g\n", (double)f);
    i += f; printf("m8 %d\n", i);
    f = 0.0f;
    printf("m9 %.9g\n", (double)(-f));
    printf("m10 %d\n", (int)(1.0f / (-f) < 0));
    return 0;
}
