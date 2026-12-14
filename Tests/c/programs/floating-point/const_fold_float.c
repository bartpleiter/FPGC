#include <stdio.h>
float k1 = 0.1f + 0.2f;
int main(void) {
    printf("%.17g\n", (double)k1);
    printf("%.17g\n", (double)(0.1f + 0.2f));
    return 0;
}
