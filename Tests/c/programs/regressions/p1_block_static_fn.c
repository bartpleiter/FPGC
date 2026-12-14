// error: invalid storage class
#include <stdio.h>
static int seven(void) { return 7; }
int main(void) {
    static int seven(void);   /* 6.7.1p3: a block-scope function declaration takes no storage class but extern */
    printf("%d\n", seven());
    return 0;
}
