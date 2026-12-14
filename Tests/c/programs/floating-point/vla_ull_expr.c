#include <stdio.h>
int main(void) {
    unsigned long long k = 2;
    double dv[k + 1];
    dv[k] = 2.5;
    printf("%d %g\n", (int)sizeof dv, dv[k]);
    return 0;
}
