#include <stdio.h>
#if (-9223372036854775807 - 1) % -1 == 0
#define R 1
#else
#define R 0
#endif
int main(void) { printf("%d\n", R); return 0; }
