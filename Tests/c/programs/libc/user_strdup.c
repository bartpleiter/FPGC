#include <stdio.h>
#include <string.h>
#include <stdlib.h>
char *strdup(const char *s) {
    char *d = malloc(strlen(s) + 1);
    if (d) strcpy(d, s);
    return d;
}
int main(void) {
    char *p = strdup("abc");
    printf("%s %d\n", p, (int)strlen(p));
    return 0;
}
