#include <stdio.h>
int main(void) {
    char c = 99;
    short s = -300;
    unsigned char uc = 250;
    unsigned short us = 65000;
    double d = 0.5, r;
    r = 1.0 + c; printf("%g\n", r);
    r = d * s; printf("%g\n", r);
    r = uc - d; printf("%g\n", r);
    r = us + d; printf("%g\n", r);
    r = d < c; printf("%g\n", r);
    return 0;
}
