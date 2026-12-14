/* strdup (libc/string.c): a malloc'd copy of the string. glibc's <string.h> declares it
   only for POSIX, and gcc's output is the expected one. */
#define _POSIX_C_SOURCE 200809L
#include <string.h>
#include <stdio.h>
int main(void)
{
    char *d = strdup("hi");
    printf("%d %d %d\n", d != NULL, d && strcmp(d, "hi") == 0,
        d && strdup("hi") != d);
    return 0;
}
