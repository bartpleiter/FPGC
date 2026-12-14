#include <stdio.h>
int main(void) {
    int a = 3, b = 0;
    float x = a ? 1.5f : 2.5f;
    float y = b ? 1.5f : 0.1f + 0.2f;
    float z;
    z = a ? 0.1f : 0.2f;
    printf("%.9g %.9g %.9g\n", (double)x, (double)y, (double)z);
    return 0;
}
