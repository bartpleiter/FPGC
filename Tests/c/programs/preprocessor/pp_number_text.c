/* pp-numbers that are no valid constant are still valid
 * preprocessing tokens (6.4.8): in skipped groups, #error text, # and ##. Only a
 * pp-number used as a constant must be one (6.4.4). */
#include <stdio.h>
#define N 5
#if N < 1 || N > 6
#  error N must be in 1..6
#endif
#if 0
#  error 1.2.3 and 0x1.8 and 1e+ and 1e5e5 and 08 and 10abc and 1.5abc
#endif
#define S(x) #x
#define X(x) S(x)
#define CAT(a, b) a##b
int main(void) {
    printf("%s %s %s %s\n", S(1..6), S(1.2.3), S(0x1.8), S(1e+));
    printf("%s %s\n", S(1e5e5), S(10abc));
    printf("%s\n", X(CAT(1., 5)));
    printf("%g %d\n", CAT(1., 5), N);
    return 0;
}
