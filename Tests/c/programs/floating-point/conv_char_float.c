#include <stdio.h>
int main(void) {
    unsigned char uc = 255;
    signed char sc = -128;
    _Bool bo = 1;
    printf("%.9g\n", (double)(float)uc);
    printf("%.9g\n", (double)(float)sc);
    printf("%.9g\n", (double)(float)bo);
    return 0;
}
