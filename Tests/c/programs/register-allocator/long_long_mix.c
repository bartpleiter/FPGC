/* 64-bit arithmetic in a loop (each value two registers) with 32-bit values alongside */
#include <stdio.h>

int main(void)
{
    unsigned long long h = 1469598103934665603ULL, acc = 0;
    long long s = -5;
    int i, n32 = 7;
    for (i = 0; i < 300; i++) {
        h ^= (unsigned long long)(i * 2654435761u);
        h *= 1099511628211ULL;
        acc += h >> (i % 61);
        s = (s % 1000000007LL) * 3 + (long long)(h & 0xffff) - n32;
        if (s > 1000000000000LL)
            s /= 7;
        n32 = (int)(h >> 40) ^ n32;
    }
    printf("%llu %llu %lld %d\n", h, acc, s, n32);
    return (int)(acc & 0x7f);
}
