#include <stdio.h>
#define double 3
#ifdef double
#define A 1
#else
#define A 0
#endif
int main(void) { printf("%d\n", A); return 0; }
