/* 6.5.15p5: ?: with a float and a double operand: the result is double */
#include <stdio.h>
int main(void) {
    float f = 1.5f;
    printf("%g\n", 1 ? f : 2.0);
    printf("%g\n", 0 ? 1.0f : 2.0);
    return 0;
}
