/* rename (libc/stdio.c): a source that is not there is ENOENT */
#include <stdio.h>
#include <errno.h>
int main(void)
{
    int r = rename("no_such_file_0113", "no_such_file_0113b");
    printf("%d %d\n", r, errno == ENOENT);
    return 0;
}
