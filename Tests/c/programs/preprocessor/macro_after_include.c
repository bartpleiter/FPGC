/* a macro defined in a header after that header's own #include of another. */
#include <stdio.h>
#include "inc/outer.h"
static int err_is_error(int x) { return x + 1; }
static int through_macro(void) { return huf_is_error(2); }
#undef huf_is_error
unsigned huf_is_error(unsigned long code) { return code > 10; }
int main(void) {
    printf("%d %u %u\n", through_macro(), huf_is_error(20), huf_is_error(3));
    return 0;
}
