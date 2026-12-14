// error: macro names must be identifiers
#include <stdio.h>
#ifdef 3
int a = 1;
#else
int a = 2;
#endif
int main(void) { printf("%d\n", a); return 0; }
