#include <stdio.h>
float addf(float a, float b) { return a + b; }
int main(void) {
    float r = addf(0.1f, 0.2f);
    double d = addf(0.1f, 0.2f);
    printf("%.17g %.17g\n", (double)r, d);
    return 0;
}
