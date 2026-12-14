#include <stdio.h>
#include <math.h>
int main(void) {
    /* overflow: the result is HUGE_VAL, and errno is ERANGE (C99 7.12.7.4p3) */
    printf("pow(2, 1024) = %.17g\n", pow(2.0, 1024.0));
    printf("pow(10, 400) = %.17g\n", pow(10.0, 400.0));
    return 0;
}
