#include <stdio.h>
int main(void) {
    float a = 1.0f, b = 3.0f;
    float f = 1.0f / 3.0f;
    float g = a / b;
    float h = 1.0f / 3;
    printf("%.9g %.9g %.9g\n", (double)f, (double)g, (double)h);
    printf("%.9g\n", (double)(float)(1.0 / 3.0));
    printf("%.9g\n", (double)(1.0f / 3));
    printf("%.9g\n", (double)(1.0f / 3.0f));
    return 0;
}
