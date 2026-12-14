/* 6.6p3, 6.5.7p4: an unsigned constant shift right in a static initializer, the operand is a 32-bit unsigned negation */
#include <stdio.h>
unsigned s1 = -(unsigned)1 >> 31;
unsigned s2 = (unsigned)-1 / 2;
int main(void) {
    printf("%u %u\n", s1, s2);
    return 0;
}
