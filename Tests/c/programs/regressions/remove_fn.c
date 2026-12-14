/* remove (libc/stdio.c): a name that is not there is ENOENT, as
 * POSIX says (the RAM disk's own names fail EROFS, which needs a disk). */
#include <stdio.h>
#include <errno.h>
int main(void)
{
    int r = remove("no_such_file_0113");
    printf("%d %d\n", r, errno == ENOENT);
    return 0;
}
