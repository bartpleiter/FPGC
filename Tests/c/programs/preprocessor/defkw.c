#include <stdio.h>
#define double 3
#if defined(double)
#define B 1
#else
#define B 0
#endif
int main(void) { printf("%d\n", B); return 0; }
