#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
/* strtof of "inf" is a value, not an overflow: errno stays 0 (ERANGE is for overflow only, 7.20.1.3p10) */
int main(void) {
    char a[] = "inf", b[] = "-INFINITY";
    char *end;
    errno = 0;
    float f = strtof(a, &end);
    printf("inf: errno=%d end=%d v=%d\n", errno, (int)(end - a), f > 1e30f);
    errno = 0;
    f = strtof(b, &end);
    printf("-INFINITY: errno=%d end=%d v=%d\n", errno, (int)(end - b), f < -1e30f);
    return 0;
}
