#include <stdio.h>
int f(int a), g(int a), a, *h(void), b[2] = { 4, 5 };
static int s1(int), s2(int);
int f(int a) { return a + 1; }
int g(int a) { return a * 2; }
int *h(void) { return b; }
static int s1(int v) { return v - 1; }
static int s2(int v) { return v * v; }
int main(void) {
    int k(int), m = 3, n(void);
    a = 10;
    printf("%d %d %d %d %d %d %d\n", f(a), g(a), h()[1], s1(m), s2(m), k(m), n());
    return 0;
}
int k(int v) { return v + 100; }
int n(void) { return 9; }
