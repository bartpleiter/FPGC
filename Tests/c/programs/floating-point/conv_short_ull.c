#include <stdio.h>
int main(void) {
    float f = 40000.0f, g = -1234.5f;
    short s = -7; unsigned short us = 65535;
    unsigned long long ull = 18446744073709551615ULL;
    long long sll = -123456789012LL;
    printf("s1 %d %d\n", (short)g, (int)(short)f);
    printf("s2 %u\n", (unsigned short)f);
    printf("s3 %.9g %.9g\n", (double)(float)us, (double)(float)s);
    printf("s4 %.9g\n", (double)(float)sll);
    printf("s5 %llu\n", (unsigned long long)(float)1048576.0f);
    printf("s6 %.9g\n", (double)(float)ull);
    return 0;
}
