// error: enumerator value
#include <stdio.h>
enum E { SMALL = 1, BIG = 0x100000000LL };
int main(void) {
    enum E e = SMALL;
    printf("%d\n", (int)e);
    return 0;
}
