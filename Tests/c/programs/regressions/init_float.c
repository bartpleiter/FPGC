/* 6.7.8p11: static initializers of arithmetic types converted to the object's type */
#include <stdio.h>
int i = 2.9;
unsigned char uc = 257;
double d = 3;
float f = 1.0 / 4;
long l = 'a';
short sh[2] = { -1.5, 65537 };
int main(void) {
    printf("%d %d %g %g %ld %d %d\n", i, uc, d, f, l, sh[0], sh[1]);
    return 0;
}
