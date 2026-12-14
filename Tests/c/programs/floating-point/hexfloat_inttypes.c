#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

static const double lim = 0x1p63;
static double tab[] = { 0x1.8p1, 0x.4p2, 0xAp-2, 0x1P+4, -0x1.fffffep127 };

int main(void) {
    float f = 0x1.0p-1f;
    double big = 9223372036854775808.0;
    printf("%d %d %d\n", lim == big, big < 0x1p63, -big >= -0x1p63);
    printf("%d %d %d %d %d\n", (int)tab[0], (int)(tab[1] * 10), (int)(tab[2] * 100), (int)tab[3], tab[4] < -1e38);
    printf("%d %d\n", (int)(f * 10), (int)(0x.8p1 + 0x1p-1));
    uint64_t u = UINT64_C(1) << 40;
    int64_t s = INT64_MIN + 1;
    printf("%" PRIu64 " %" PRId64 " %" PRIx64 " %" PRIi64 "\n", u, s, (uint64_t)(u | 0xabc), (int64_t)-12345678901LL);
    printf("%" PRIu32 " %" PRId32 " %" PRIx32 " %08" PRIX32 "\n", (uint32_t)4000000000u, (int32_t)-5, (uint32_t)0xbeef, (uint32_t)0xbeef);
    printf("[%-6" PRId64 "] [%10" PRIu64 "]\n", (int64_t)-42, (uint64_t)123456789012ULL);
    return 0;
}
