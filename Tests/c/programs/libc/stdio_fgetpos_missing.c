#include <stdio.h>
int main(void) {
    FILE *f = stdin;
    fpos_t pos;
    if (fgetpos(f, &pos) == 0)
        printf("ok\n");
    return 0;
}
