/* 64-bit division of values of every width (random, fixed seed), with the identity checked */
#include <stdio.h>

static unsigned long long state = 0x9E3779B97F4A7C15ULL;

static unsigned long long next(void)
{
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return state;
}

int main(void)
{
    unsigned long long sum = 0;
    int i, bad = 0;
    for (i = 0; i < 1500; i++) {
        unsigned long long n, d, k;
        long long sn, sd;
        n = next();                     /* one call a statement: the order is fixed */
        k = next() % 64;
        n >>= k;
        d = next();
        k = next() % 64;
        d >>= k;
        if (d == 0)
            d = 1 + (unsigned long long)i;
        if (n / d * d + n % d != n || n % d >= d)
            bad++;
        sum = sum * 1000003u + n / d + (n % d) * 7;
        sn = (long long)(n >> 1) * ((i & 1) ? -1 : 1);
        sd = (long long)(d >> 1 | 1) * ((i & 2) ? -1 : 1);
        if (sn / sd * sd + sn % sd != sn)
            bad++;
        sum ^= (unsigned long long)(sn / sd) + ((unsigned long long)(sn % sd) << 3);
    }
    printf("%llx bad=%d\n", sum, bad);
    return bad;
}
