/* atof (libc/stdlib.c): strtod(s, NULL), the exact one */
#include <stdlib.h>
#include <stdio.h>
int main(void)
{
    printf("%.15g %.15g %.15g\n", atof("3.14159265358979"),
        atof("-0.5e2"), atof("0"));
    return 0;
}
