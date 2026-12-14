// error: invalid floating constant
#include <stdio.h>
int main(void) { double d = 0x1p; printf("%g\n", d); return 0; }
