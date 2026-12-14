#include <stdio.h>
int main(void) {
    double d;
    d = (double)(char)-7; printf("%g\n", d);
    d = (double)(unsigned char)250; printf("%g\n", d);
    d = (double)(short)-12345; printf("%g\n", d);
    d = (double)(unsigned short)65535; printf("%g\n", d);
    d = (double)(_Bool)7; printf("%g\n", d);
    return 0;
}
