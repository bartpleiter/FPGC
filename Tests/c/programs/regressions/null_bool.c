/* 6.3.1.2: a null pointer converted to _Bool is 0 */
#include <stdio.h>
int main(void) {
    int *z = 0;
    _Bool b = z;
    printf("%d\n", b);
    return 0;
}
