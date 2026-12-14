#include <stdio.h>
int main(void) {
    float a = 2.0f, z = 0.0f;
    if (a) printf("a true\n");
    if (z) printf("z true\n"); else printf("z false\n");
    return 0;
}
