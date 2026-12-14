#include <stdio.h>
float twice(float x) { return x * 2.0f; }
float third(float x) { return x / 3.0f; }
double widen(float x) { return x; }
float sum3(float a, float b, float c) { return a + b + c; }
float (*fp)(float) = twice;
int main(void) {
    float a = 0.1f;
    printf("p1 %.9g\n", (double)twice(a));
    printf("p2 %.9g\n", (double)third(a));
    printf("p3 %.17g\n", widen(a));
    printf("p4 %.9g\n", (double)sum3(0.1f, 0.2f, 0.3f));
    printf("p5 %.9g\n", (double)fp(a));
    printf("p6 %.9g\n", (double)(*fp)(third(1.0f)));
    return 0;
}
