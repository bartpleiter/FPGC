#include <stdio.h>
int main(void) {
    float a = 2.0f;
    while (a) { printf("a %.9g\n", (double)a); a = 0.0f; }
    return 0;
}
