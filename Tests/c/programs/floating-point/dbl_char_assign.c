#include <stdio.h>
struct sd { double d; };
int main(void) {
    char c = -4; unsigned short us = 65000; double d = 0.25; struct sd s; int sel = 1; double arr[2];
    double r;
    r = sel ? c : d; printf("%g\n", r);
    s.d = c; printf("%g\n", s.d);
    arr[0] = us; printf("%g\n", arr[0]);
    r = c; printf("%g\n", r);
    return 0;
}
