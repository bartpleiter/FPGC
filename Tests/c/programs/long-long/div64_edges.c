/* 64-bit unsigned and signed division and remainder at the edges */
#include <stdio.h>

static const unsigned long long U[] = {
    0ULL, 1ULL, 2ULL, 3ULL, 7ULL, 0xFFFFULL, 0x10000ULL, 0xFFFFFFFFULL, 0x100000000ULL, 0x100000001ULL,
    0x12345678ULL, 0x123456789ULL, 0xFFFFFFFF00000000ULL, 0x8000000000000000ULL, 0x7FFFFFFFFFFFFFFFULL,
    0xFFFFFFFFFFFFFFFFULL, 0xFFFFFFFFFFFFFFFEULL, 0x00000001FFFFFFFFULL, 0x0000FFFF0000FFFFULL,
    0xDEADBEEFCAFEBABEULL, 1000000007ULL, 0x80000000ULL, 0x7FFFFFFFULL, 0x1000000000000ULL
};
#define N (int)(sizeof U / sizeof U[0])

int main(void)
{
    unsigned long long qs = 0, rs = 0;
    long long sq = 0, sr = 0;
    int i, j, lines = 0;
    for (i = 0; i < N; i++)
        for (j = 1; j < N; j++) {      /* U[0] is 0: never a divisor */
            unsigned long long n = U[i], d = U[j];
            long long sn = (long long)n, sd = (long long)d;
            qs = qs * 31 + n / d;
            rs = rs * 37 + n % d;
            if (!(sn == (-0x7FFFFFFFFFFFFFFFLL - 1) && sd == -1)) {
                sq = (long long)((unsigned long long)sq * 41u + (unsigned long long)(sn / sd));
                sr = (long long)((unsigned long long)sr * 43u + (unsigned long long)(sn % sd));
            }
            if ((i * N + j) % 53 == 0 && lines++ < 12)
                printf("%llx / %llx = %llx r %llx; signed %lld / %lld = %lld r %lld\n", n, d, n / d, n % d,
                       sn, sd, sd == -1 && sn == (-0x7FFFFFFFFFFFFFFFLL - 1) ? 0 : sn / sd,
                       sd == -1 && sn == (-0x7FFFFFFFFFFFFFFFLL - 1) ? 0 : sn % sd);
        }
    printf("%llx %llx %llx %llx\n", qs, rs, (unsigned long long)sq, (unsigned long long)sr);
    return (int)(qs & 0x7f);
}
