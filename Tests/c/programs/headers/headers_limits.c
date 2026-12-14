#include <limits.h>
#include "inc/pr.h"
int main(void) {
    char c = CHAR_MIN;
    pr(CHAR_BIT); pr(SCHAR_MIN); pr(SCHAR_MAX); pr(UCHAR_MAX); pr(CHAR_MIN); pr(CHAR_MAX); pr(c);
    pr(SHRT_MIN); pr(SHRT_MAX); pr(USHRT_MAX); pr(INT_MIN); pr(INT_MAX); pr(UINT_MAX == 4294967295u);
    pr(LONG_MIN == INT_MIN); pr(LONG_MAX == INT_MAX); pr(ULONG_MAX == UINT_MAX); pr(sizeof(LONG_MAX)); pr(sizeof(ULONG_MAX));
    pr((int)(LLONG_MAX >> 32)); pr(LLONG_MIN < 0); pr((int)(ULLONG_MAX >> 63)); pr(sizeof(LLONG_MIN)); pr(sizeof(INT_MIN));
    pr(INT_MIN / 2); pr(-INT_MAX - 1 == INT_MIN); pr(UINT_MAX + 1u == 0);
#if INT_MAX > 32767 && LONG_MAX == INT_MAX && CHAR_MIN < 0
    pr(1);
#else
    pr(0);
#endif
#if ULLONG_MAX == 18446744073709551615u && LLONG_MIN < 0
    pr(2);
#endif
    return CHAR_BIT;
}
