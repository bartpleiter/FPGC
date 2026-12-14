#include <stdio.h>
float addf(float a, float b) { return a + b; }
float mulf(float a, float b) { return a * b; }
int main(void) {
    printf("%.17g\n", (double)addf(0.1f, 0.2f));
    printf("%.17g\n", (double)mulf(0.1f, 0.3f));
    return 0;
}
