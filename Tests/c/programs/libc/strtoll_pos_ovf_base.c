/* C99 7.20.1.4p1: on overflow the result is LLONG_MAX (positive) and errno is
   ERANGE. libc/stdlib.c:187-196 (strtoll) checks only the accumulator for the
   positive case, not overflow64, so a wrapped accumulator in range is returned
   with errno 0. Base 10 saturates correctly; base 28 does not.
   Expected: gcc prints "9223372036854775807 22 34", b32cc prints a wrapped value with errno 0. */
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
int main(void) {
    const char *s = "9999999999999999999999";
    char *e;
    long long v;
    errno = 0;
    v = strtoll(s, &e, 28);
    printf("%lld %d %d\n", v, (int)(e - s), errno);
    return 0;
}
