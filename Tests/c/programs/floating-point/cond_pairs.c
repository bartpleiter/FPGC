#include <stdio.h>
int main(void) {
    int a = 1, b = 0;
    float f = 2.5f, g = 0.1f;
    double d = 0.1;
    char c = 'A';
    unsigned u = 4000000000u;
    printf("c1 %.9g\n", (double)(a ? f : g));
    printf("c2 %.9g\n", (double)(b ? f : 1));
    printf("c3 %.17g\n", (double)(a ? f : d));
    printf("c4 %.9g\n", (double)(b ? c : g));
    printf("c5 %.9g\n", (double)(a ? u : f));
    printf("c6 %.9g\n", (double)(a ? 1.5f : 2.5));
    printf("c7 %.9g\n", (double)(b ? 16777217.0f : 0.1f));
    printf("c8 %d\n", (int)(a ? f : g));
    return 0;
}
