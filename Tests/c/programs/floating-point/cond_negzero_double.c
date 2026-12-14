#include <stdio.h>
int main(void) {
    double z = -0.0;
    if (z) printf("neg zero true\n"); else printf("neg zero false\n");
    while (z) { printf("loop\n"); break; }
    printf("%d\n", z ? 1 : 0);
    return 0;
}
