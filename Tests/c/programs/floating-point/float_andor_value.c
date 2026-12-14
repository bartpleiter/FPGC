#include <stdio.h>
int main(void) {
    float a = 1.5f, z = 0.0f, c = -3.25f;
    int r1 = a && z;
    int r2 = z || c;
    printf("and %d or %d\n", r1, r2);
    printf("direct %d %d\n", a && z, z || c);
    return 0;
}
