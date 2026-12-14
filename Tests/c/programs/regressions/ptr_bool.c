/* 6.3.1.2: a pointer converted to _Bool is 1 when non-null (a single initializer) */
#include <stdio.h>
int main(void) {
    int x = 1;
    _Bool b = &x;
    printf("%d\n", b);
    return 0;
}
