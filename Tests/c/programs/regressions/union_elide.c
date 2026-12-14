/* 6.7.8p20: brace elision into a union member: the next initializers go to the union and then to the next member */
#include <stdio.h>
union U { int b; char c; };
struct A { int a; union U u; int d; } xa = { 1, 2, 3 };
int main(void) { printf("%d %d %d\n", xa.a, xa.u.b, xa.d); return 0; }
