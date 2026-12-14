#include <stdio.h>
int main(void) {
    int a = 1, b = 0;
    float f = 2.5f;
    printf("%.9g\n", (double)(b ? f : 1));
    printf("%.9g\n", (double)(a ? 1 : f));
    return 0;
}
