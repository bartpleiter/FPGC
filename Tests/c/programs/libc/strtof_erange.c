/* C99 7.20.1.3p4: if the correct value is outside the range of representable
   values, the function returns HUGE_VAL (HUGE_VALF for strtof) and stores ERANGE
   in errno. libc/stdlib.c:760 defines strtof as (float)strtod(), and the ERANGE
   logic near line 725 is not applied to the float result, so 1e300 converts to
   inf with errno 0. */
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
int main(void) {
    const char *s = "1e300";
    char *e;
    float f;
    errno = 0;
    f = strtof(s, &e);
    printf("%d %d\n", (int)(e - s), errno);
    return 0;
}
