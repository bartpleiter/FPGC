/* strdup.c: strdup (POSIX), in a file of its own so that the archive link takes the
   member only when no input defines strdup: a program's own strdup of a libc name C99
   does not reserve wins over the library's. */
#include <string.h>
#include <stdlib.h>

char *strdup(const char *s) /* POSIX: a malloc'd copy; NULL stays NULL */
{
    size_t n;
    char *d;
    n = strlen(s) + 1;
    d = malloc(n);
    if (d != NULL)
        memcpy(d, s, n);
    return d;
}