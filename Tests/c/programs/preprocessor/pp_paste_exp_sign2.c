#include <stdio.h>
#define cat(a, b) a##b
#define str(x) #x
#define xstr(x) str(x)
int main(void) {
    printf("%s\n", xstr(cat(1.2e, +3)));
    printf("%s\n", xstr(cat(0x1p, -2)));
    return 0;
}
