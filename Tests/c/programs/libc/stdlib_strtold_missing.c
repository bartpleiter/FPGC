#include <stdio.h>
#include <stdlib.h>
int main(void) {
    char *end;
    long double d = strtold("2.5", &end);
    printf("%g\n", (double)d);
    return 0;
}
