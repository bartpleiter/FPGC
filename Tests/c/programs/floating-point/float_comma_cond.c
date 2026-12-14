#include <stdio.h>
int main(void) {
    float a = 0.5f, b = 2.0f;
    float r;
    r = (a = a + 1.0f, b * a);
    printf("comma %.9g %.9g\n", (double)r, (double)a);
    if (a) printf("true\n");
    if (a - 1.5f) printf("nonzero\n"); else printf("zero\n");
    while (b) { b = b - 1.0f; }
    printf("b %.9g\n", (double)b);
    printf("sz %d %d\n", (int)sizeof(a + 1.0), (int)sizeof(a * 2.0f));
    return 0;
}
