/* 6.7.5.3p15: an empty '()' declaration after a prototype is compatible when the parameters are promotion-stable */
#include <stdio.h>
int f(int x);
int f();
int g(int a, double b);
int g();
int f(int x) { return x * 2; }
int g(int a, double b) { return a + (int)b; }
int main(void) {
    printf("%d %d\n", f(3), g(1, 2.0));
    return 0;
}
