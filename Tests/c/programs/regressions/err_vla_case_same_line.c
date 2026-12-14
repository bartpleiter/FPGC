// error: jump into the scope
#include <stdio.h>
int f(int n) { int r = 0; switch (n) { int a[n]; case 1: r = 1; } return r; }
int main(void) { printf("%d\n", f(1)); return 0; }
