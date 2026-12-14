// error: invalid suffix
#include <stdio.h>
#if 0x
int a = 1;
#else
int a = 2;
#endif
int main(void) { printf("%d\n", a); return 0; }
