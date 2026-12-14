// error: invalid floating constant
#include <stdio.h>
int main(void) { double d = 1.2.3; printf("%g\n", d); return 0; }
