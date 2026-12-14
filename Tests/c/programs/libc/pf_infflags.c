#include <stdio.h>
#include <math.h>
int main(void) {
    double inf = HUGE_VAL;
    printf("[%+f][% f][%+e][% g]\n", inf, inf, inf, inf);
    return 0;
}
