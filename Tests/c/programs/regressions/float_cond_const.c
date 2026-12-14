#include <stdio.h>
/* a ?: of two float constants, folded (a heap overflow in fold.c) */
int main(void) {
    int a = 1, b = 0;
    printf("c7 %.9g %.9g\n", (double)(b ? 16777217.0f : 0.1f), (double)(a ? 16777217.0f : 0.1f));
    return 0;
}
