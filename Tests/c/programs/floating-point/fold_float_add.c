#include <stdio.h>
int main(void) {
    float a = 16777216.0f, b = 1.0f;
    printf("%.9g\n", (double)(a + b));
    printf("%.9g\n", (double)(1.0e38f * 10.0f));
    printf("%.9g\n", (double)(1.0f / 3.0f * 3.0f));
    return 0;
}
