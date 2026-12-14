#include <stdio.h>
#include <stdlib.h>
int main(void) {
    char *end;
    float f = strtof("1.5x", &end);
    printf("%g %s\n", f, end);
    return 0;
}
