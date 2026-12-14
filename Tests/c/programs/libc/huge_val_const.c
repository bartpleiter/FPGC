#include <math.h>
#include <stdio.h>
static const double big = HUGE_VAL;
double table[2] = { HUGE_VAL, -HUGE_VAL };
int main(void) {
    printf("%g %g %d\n", big, table[1], big > 1e300);
    return 0;
}
