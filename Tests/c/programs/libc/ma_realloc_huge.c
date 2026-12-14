#include <stdio.h>
#include <stdlib.h>
int main(void) {
    char *p = malloc(32), *q;
    p[0] = 'x';
    q = realloc(p, (size_t)-8);
    printf("%d\n", q == NULL);
    q = realloc(p, (size_t)-16);
    printf("%d\n", q == NULL);
    if (q) free(q); else free(p);
    return 0;
}
