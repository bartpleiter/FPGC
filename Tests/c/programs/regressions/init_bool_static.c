/* 6.7.8p11, 6.3.1.2: a static _Bool initialized from a non-zero floating constant is 1 */
#include <stdio.h>
_Bool b1 = 0.5;
_Bool b2 = 2.0;
int main(void) {
    printf("%d %d\n", (int)b1, (int)b2);
    return 0;
}
