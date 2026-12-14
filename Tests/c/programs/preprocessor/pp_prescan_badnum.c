#include <stdio.h>
#define str(x) #x
#define xstr(x) str(x)
#define cat(a, b) a##b
int main(void) {
    printf("%s\n", xstr(1p));
    printf("%s\n", xstr(1.2.3));
    printf("%s\n", xstr(cat(.5, e-2)));
    return 0;
}
