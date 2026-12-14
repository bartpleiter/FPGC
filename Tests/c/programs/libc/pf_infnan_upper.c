#include <stdio.h>
#include <math.h>
int main(void) {
    double inf = HUGE_VAL, ninf = -HUGE_VAL;
    printf("[%F][%E][%G]\n", inf, inf, inf);
    printf("[%F][%E][%G]\n", ninf, ninf, ninf);
    printf("[%8F][%-8E][%-+G]\n", inf, inf, inf);
    return 0;
}
