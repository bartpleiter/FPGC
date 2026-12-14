/* printf's %a of a negative value (C99 7.19.6.1p8) prints the sign first, as glibc does:
   -0x1p+0, not 0x1p+0-. Every FAIL line of the other tests prints a value with %a, so this is checked.
   Printed: FAIL lines. Exit status 1 if one differs from the text glibc prints. */
#include <stdio.h>
#include <string.h>

int main(void) {
    char buf[64];
    int bad = 0;
    sprintf(buf, "%a", -1.0);
    if (strcmp(buf, "-0x1p+0") != 0) { printf("FAIL %%a of -1.0 is %s\n", buf); bad++; }
    sprintf(buf, "%a", -0.5);
    if (strcmp(buf, "-0x1p-1") != 0) { printf("FAIL %%a of -0.5 is %s\n", buf); bad++; }
    sprintf(buf, "%a", 2.0);
    if (strcmp(buf, "0x1p+1") != 0) { printf("FAIL %%a of 2.0 is %s\n", buf); bad++; }
    printf("test 15 printf %%a sign: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
