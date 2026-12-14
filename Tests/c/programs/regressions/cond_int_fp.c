/* 6.5.15p5: ?: with an int and a double operand: arithmetic type, usual arithmetic conversions */
#include <stdio.h>
int main(void) {
    printf("%g\n", 0 ? 1 : 2.5);
    return 0;
}
