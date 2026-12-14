#include <stdio.h>
int main(void) {
    unsigned short us = 65535;
    short s = -7;
    printf("%.9g\n", (double)(float)us);
    printf("%.9g\n", (double)(float)s);
    return 0;
}
