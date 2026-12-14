/* strings.c: POSIX.1-2008's case-insensitive comparisons (for Doom).
 * Folding is ASCII-only (the C locale), as POSIX says. */
#include <strings.h>

static int fold(unsigned char c)
{
    return (c >= 'A' && c <= 'Z') ? c + ('a' - 'A') : c;
}

int strcasecmp(const char *a, const char *b)
{
    int ca, cb;
    while (1) {
        ca = fold((unsigned char)*a);
        cb = fold((unsigned char)*b);
        if (ca != cb)
            return ca - cb;
        if (ca == 0)
            return 0;
        a++;
        b++;
    }
}

int strncasecmp(const char *a, const char *b, size_t n)
{
    size_t i;
    int ca, cb;
    for (i = 0; i < n; i++) {
        ca = fold((unsigned char)a[i]);
        cb = fold((unsigned char)b[i]);
        if (ca != cb)
            return ca - cb;
        if (ca == 0)
            return 0;
    }
    return 0;
}