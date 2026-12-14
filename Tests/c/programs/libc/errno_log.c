#include <errno.h>
#include <math.h>
#include <stdio.h>
int main(void) {
    double d;
    errno = 0;
    d = sqrt(-1.0);
    printf("%d %d\n", errno == EDOM, d != d);
    errno = 0;
    d = log(0.0);
    printf("%d %d\n", errno == ERANGE, d < 0);
    return 0;
}
