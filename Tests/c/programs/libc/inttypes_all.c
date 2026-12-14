/* C99 7.8: every PRI and SCN macro of <inttypes.h>, and its functions */
#include <inttypes.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <errno.h>
int main(void) {
    int8_t a8 = -100; uint8_t u8 = 200; int16_t a16 = -30000; uint16_t u16 = 60000;
    int32_t a32 = -2000000000; uint32_t u32 = 4000000000u; int64_t a64 = -9000000000000000000LL; uint64_t u64 = 18000000000000000000ULL;
    int_least8_t l8 = -5; int_least16_t l16 = -300; int_least32_t l32 = -70000; int_least64_t l64 = -5000000000LL;
    uint_least8_t ul8 = 250; uint_least16_t ul16 = 65000; uint_least32_t ul32 = 4000000001u; uint_least64_t ul64 = 6000000000ULL;
    int_fast8_t f8 = -7; int_fast16_t f16 = -301; int_fast32_t f32 = -70001; int_fast64_t f64 = -5000000001LL;
    uint_fast8_t uf8 = 251; uint_fast16_t uf16 = 65001; uint_fast32_t uf32 = 4000000002u; uint_fast64_t uf64 = 6000000001ULL;
    intmax_t im = INTMAX_MIN; uintmax_t um = UINTMAX_MAX; intptr_t ip = -12345; uintptr_t up = 54321;
    printf("%" PRId8 " %" PRIi8 " %" PRIo8 " %" PRIu8 " %" PRIx8 " %" PRIX8 "\n", a8, a8, u8, u8, u8, u8);
    printf("%" PRId16 " %" PRIi16 " %" PRIo16 " %" PRIu16 " %" PRIx16 " %" PRIX16 "\n", a16, a16, u16, u16, u16, u16);
    printf("%" PRId32 " %" PRIi32 " %" PRIo32 " %" PRIu32 " %" PRIx32 " %" PRIX32 "\n", a32, a32, u32, u32, u32, u32);
    printf("%" PRId64 " %" PRIi64 " %" PRIo64 " %" PRIu64 " %" PRIx64 " %" PRIX64 "\n", a64, a64, u64, u64, u64, u64);
    printf("%" PRIdLEAST8 " %" PRIdLEAST16 " %" PRIdLEAST32 " %" PRIdLEAST64 "\n", l8, l16, l32, l64);
    printf("%" PRIuLEAST8 " %" PRIoLEAST16 " %" PRIxLEAST32 " %" PRIXLEAST64 " %" PRIiLEAST8 "\n", ul8, ul16, ul32, ul64, l8);
    printf("%" PRIdFAST8 " %" PRIdFAST16 " %" PRIdFAST32 " %" PRIdFAST64 "\n", f8, f16, f32, f64);
    printf("%" PRIuFAST8 " %" PRIoFAST16 " %" PRIxFAST32 " %" PRIXFAST64 " %" PRIiFAST16 "\n", uf8, uf16, uf32, uf64, f16);
    printf("%" PRIdMAX " %" PRIuMAX " %" PRIxMAX " %" PRIdPTR " %" PRIuPTR " %" PRIxPTR "\n", im, um, um, ip, up, up);
    {
        int8_t s8; uint8_t t8; int16_t s16; uint16_t t16; int32_t s32; uint32_t t32; int64_t s64; uint64_t t64;
        intmax_t sm; uintmax_t tm; intptr_t sp; uintptr_t tp; int_least16_t sl; uint_fast32_t tf;
        int n = sscanf("-12 ff -1234 777 -99999 abcdef01 -123456789012 1777777777777777777777 -42 42 -7 7f -300 4000000003",
                       "%" SCNd8 " %" SCNx8 " %" SCNi16 " %" SCNo16 " %" SCNd32 " %" SCNx32 " %" SCNd64 " %" SCNo64
                       " %" SCNdMAX " %" SCNuMAX " %" SCNdPTR " %" SCNxPTR " %" SCNdLEAST16 " %" SCNuFAST32,
                       &s8, &t8, &s16, &t16, &s32, &t32, &s64, &t64, &sm, &tm, &sp, &tp, &sl, &tf);
        printf("%d: %d %u %d %u %ld %lx %lld %llu %lld %llu %ld %lu %d %lu\n", n, s8, t8, s16, t16, (long)s32, (unsigned long)t32,
               (long long)s64, (unsigned long long)t64, (long long)sm, (unsigned long long)tm, (long)sp, (unsigned long)tp, (int)sl, (unsigned long)tf);
    }
    {
        imaxdiv_t d = imaxdiv(-7000000000LL, 3);
        char *end;
        intmax_t v;
        printf("%lld %lld %lld\n", (long long)imaxabs(-5000000000LL), (long long)d.quot, (long long)d.rem);
        printf("%lld %llu\n", (long long)strtoimax(" -0x7fffffffffff zz", &end, 0), (unsigned long long)strtoumax("18446744073709551615", NULL, 10));
        printf("end='%s'\n", end);
        errno = 0;
        v = strtoimax("99999999999999999999", NULL, 10);
        printf("%lld %d\n", (long long)v, errno == ERANGE);
    }
    return 0;
}
