#include <stdio.h>
int main(void) {
    int a = 1;
    float f = 2.5f, g = 0.1f;
    printf("%.9g\n", (double)(a ? f : g));
    return 0;
}
