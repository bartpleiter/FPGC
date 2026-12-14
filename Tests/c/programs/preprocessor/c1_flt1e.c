// error: invalid floating constant
#include <stdio.h>
int main(void) { double d = 1e+; printf("%g\n", d); return 0; }
