#include <stdio.h>
#define cat(a, b) a##b
int main(void) {
    double d = cat(1, 2.5e+3);
    printf("%g\n", d);
    return 0;
}
