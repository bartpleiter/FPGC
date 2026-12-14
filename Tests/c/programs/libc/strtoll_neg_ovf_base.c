/* C99 7.20.1.4p1: on overflow the result is LLONG_MIN for a negative value
   and errno is ERANGE. libc/stdlib.c:192-196 (strtoll) tests only the
   accumulator, not overflow64, for a negative value, so the wrapped accumulator
   is returned. Base 10 is correct (the same text is saturated there), so
   this needs a base other than 10. Expected: gcc prints
   "-9223372036854775808 20 34", b32cc prints a wrapped value with errno 0. */
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
int main(void) {
    const char *s = "-9999999999999999999";
    char *e;
    long long v;
    errno = 0;
    v = strtoll(s, &e, 24);
    printf("%lld %d %d\n", v, (int)(e - s), errno);
    return 0;
}
