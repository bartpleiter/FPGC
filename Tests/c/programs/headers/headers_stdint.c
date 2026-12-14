#include <stdint.h>
#include "inc/pr.h"
int main(void) {
    int8_t a = -1; uint8_t b = 255; int16_t c = INT16_MIN; uint16_t d = UINT16_MAX;
    int32_t e = INT32_MIN; uint32_t f = UINT32_MAX; int64_t g = INT64_MAX; uint64_t h = UINT64_MAX;
    intptr_t ip = -5; uintptr_t up = 5; intmax_t im = INTMAX_MIN; uintmax_t um = UINTMAX_MAX;
    int_least8_t l8 = INT_LEAST8_MAX; int_fast8_t f8 = INT_FAST8_MIN; int_fast16_t f16 = INT_FAST16_MAX;
    uint_fast32_t uf32 = UINT_FAST32_MAX; int_least64_t l64 = INT_LEAST64_MIN;
    pr(sizeof(int8_t)); pr(sizeof(int16_t)); pr(sizeof(int32_t)); pr(sizeof(int64_t));
    pr(sizeof(intptr_t)); pr(sizeof(intmax_t)); pr(sizeof(int_fast8_t)); pr(sizeof(int_fast16_t));
    pr(sizeof(uint_least16_t)); pr(sizeof(int_fast64_t));
    pr(a); pr(b); pr(c); pr(d); pr(e); pr(f == 4294967295u); pr((int)(g >> 32)); pr(h == (uint64_t)-1);
    pr(ip); pr((int)up); pr(im < 0); pr((int)(um >> 40)); pr(l8); pr(f8); pr(f16); pr(uf32 == 0xFFFFFFFFu); pr(l64 < 0);
    pr((int8_t)200); pr((uint16_t)-1); pr(INT8_C(-3)); pr(UINT8_C(7)); pr(INT32_C(100000)); pr(UINT32_C(5) - 6 > 0);
    pr((int)(INT64_C(1) << 40 >> 40)); pr((int)(UINT64_C(3) << 62 >> 62)); pr((int)(INTMAX_C(9) * 2)); pr(UINTMAX_C(1) > 0);
    pr(SIZE_MAX == 4294967295u); pr(PTRDIFF_MIN < 0); pr(PTRDIFF_MAX == 2147483647); pr(SIG_ATOMIC_MAX == 2147483647);
    pr(INTPTR_MIN < 0); pr(UINTPTR_MAX == 4294967295u); pr(WCHAR_MAX == 2147483647); pr(WINT_MIN == 0); pr(WINT_MAX == 4294967295u);
    pr(INT_FAST32_MIN < 0); pr(UINT_LEAST8_MAX); pr(INT_LEAST16_MIN);
    return sizeof(uintmax_t);
}
