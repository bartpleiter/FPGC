#include <stdio.h>
int main(void) {
    float f = 0.1f;
    int i = 3;
    float r = f * i;
    printf("%.17g\n", (double)r);
    printf("%.17g\n", (double)(f * i));
    return 0;
}
