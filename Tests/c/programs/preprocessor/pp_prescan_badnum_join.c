#include <stdio.h>
#define str(x) #x
#define xstr(x) str(x)
#define JOIN(a, b) a b
int main(void) {
    printf("%s\n", xstr(JOIN(1.2.3, z)));
    return 0;
}
