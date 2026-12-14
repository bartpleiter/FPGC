/* strcasecmp and strncasecmp (libc/strings.c, for Doom). Only the
 * sign is defined by POSIX, so only the sign is compared. */
#include <strings.h>
#include <stdio.h>
int main(void)
{
    printf("%d %d %d\n", strcasecmp("Hello", "hELLO") == 0,
        strcasecmp("", "") == 0, strncasecmp("abc", "ABD", 3) < 0);
    return 0;
}
