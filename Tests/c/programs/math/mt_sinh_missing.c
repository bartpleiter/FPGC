#include <stdio.h>
#include <math.h>
/* C99 7.12.4.3 and 7.12.4.4: sinh and cosh are in math.h and defined by any libm; b32cc's libc has neither */
int main(void) {
    printf("sinh(1) = %.17g\n", sinh(1.0));
    printf("cosh(1) = %.17g\n", cosh(1.0));
    return 0;
}
