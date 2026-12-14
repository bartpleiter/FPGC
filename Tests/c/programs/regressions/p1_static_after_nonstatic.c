// error: follows non-static
#include <stdio.h>
void f(void);
static void f(void) { printf("f\n"); }
int main(void) {
    f();
    return 0;
}
