#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#include <limits.h>
int main(void) {
    long long ll[] = { 0, -1, 4294967296LL, -4294967297LL, LLONG_MAX, LLONG_MIN, 1234567890123456789LL };
    unsigned long long ull[] = { 0, 1, 0xffffffffULL, 0x100000000ULL, ULLONG_MAX, 01234567012345670123ULL };
    int i;
    size_t z = 123456;
    ptrdiff_t t = -98765;
    intmax_t j = -5000000000LL;
    uintmax_t uj = 18000000000ULL;
    printf("[%hhd] [%hhd] [%hhu] [%hhx] [%hhd] [%hho]\n", 300, -129, -1, 511, 127, 256 + 8);
    printf("[%hd] [%hd] [%hu] [%hx] [%hX] [%ho]\n", 70000, -32769, -1, 0x12345, 0xabcdef, 65536 + 9);
    printf("[%ld] [%lu] [%lx] [%lo] [%li]\n", LONG_MIN, ULONG_MAX, 0xfeedfaceUL, 8UL, -2L);
    for (i = 0; i < 7; i++) printf("[%lld] [%lli] [%20lld] [%-22lld|] [%.15lld] [%+lld]\n", ll[i], ll[i], ll[i], ll[i], ll[i], ll[i]);
    for (i = 0; i < 6; i++) printf("[%llu] [%llx] [%llX] [%llo] [%#llx] [%025llu]\n", ull[i], ull[i], ull[i], ull[i], ull[i], ull[i]);
    printf("[%zu] [%zd] [%zx] [%td] [%tu] [%jd] [%ju] [%jx]\n", z, (ptrdiff_t)z, z, t, (size_t)t, j, uj, uj);
    printf("[%d %lld %d] [%u %llu %x]\n", 1, -2LL, 3, 4u, 5ULL, 6u);
    return 0;
}
