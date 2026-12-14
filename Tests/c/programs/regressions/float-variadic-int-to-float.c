/* two float bugs from c-testsuite 00174. A float passed past the
   named parameters promotes to double (C99 6.5.2.2p7), and an integer
   assigned to a float converts before the store (C99 6.5.16.2). */
#include <stdio.h>

float g(float f) { return f; }

int main(void) {
    float a = 12.34 + 56.78;          /* 69.120003 as a float */
    a = 2;
    if (g(a) != 2.0f) return 1;
    int b = 7;
    float c = b;                      /* an integer converts, bits stay int otherwise */
    if (c != 7.0f) return 2;
    float d = 1.5f;
    d += 1;                           /* a compound op on a float keeps its value */
    if (d != 2.5f) return 3;
    return 0;
}