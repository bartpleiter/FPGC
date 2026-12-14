#include <stdio.h>
int main(void) {
    float a = 1.5f, z = 0.0f;
    if (a && z) printf("both\n"); else printf("notboth\n");
    if (z || a) printf("either\n");
    printf("%d\n", a && a);
    return 0;
}
