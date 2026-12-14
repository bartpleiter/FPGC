#include <stdio.h>
double pd(double x) { return x; }
double rd(char c) { return c; }
int main(void) {
    char c = -5; unsigned char uc = 250; short s = -1234; unsigned short us = 60000;
    printf("%g\n", pd(c));
    printf("%g\n", pd(uc));
    printf("%g\n", pd(s));
    printf("%g\n", pd(us));
    printf("%g\n", rd(c));
    return 0;
}
