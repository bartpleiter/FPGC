#include <stdio.h>
int main(void) {
    printf("%d %d\n", (int)sizeof(__DATE__), (int)sizeof(__TIME__));  /* __STDC_HOSTED__ is in predef_prog.c */
    return 0;
}
