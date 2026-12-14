/* 6.7.2p2: the type specifiers may be written in any order: double long is long double */
#include <stdio.h>
double long x = 2.5;
int main(void) {
    long double y = x;
    printf("%g\n", (double)y);
    return 0;
}
