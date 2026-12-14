// error: floating constant in preprocessor expression
#include <stdio.h>
#if 1.0
int a = 1;
#else
int a = 2;
#endif
int main(void) { printf("%d\n", a); return 0; }
