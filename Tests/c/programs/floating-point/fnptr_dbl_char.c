#include <stdio.h>
/* a char argument converted to double, here through a function pointer */
static double mixc(double d, char c) { return d + c; }
static double call(double (*p)(double, char)) { return p(2.5, 'A'); }
int main(void) { printf("%g\n", call(mixc)); return 0; }
