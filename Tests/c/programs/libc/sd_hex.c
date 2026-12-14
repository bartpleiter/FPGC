#include <stdio.h>
#include <stdlib.h>
int main(void) {
    printf("%.1f\n", strtod("0x10000000000000000", 0));
    printf("%.1f\n", strtod("0x1.8p1", 0));
    printf("%.1f\n", strtod("0x1000000000000000000000000p-40", 0));
    printf("%.1f\n", strtod("0xffffffffffffffff", 0));
    printf("%.1f\n", strtod("0x0.00000000000000001p0", 0));
    printf("%.1f\n", strtod("0x1.00000000000000000000001p0", 0));
    return 0;
}
