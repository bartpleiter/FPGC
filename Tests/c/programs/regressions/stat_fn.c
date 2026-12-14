/* stat (libc/files.c): a name that is not there is ENOENT (a RAM
 * disk's file gives its size and S_IFREG, which needs a disk to test). */
#include <sys/stat.h>
#include <stdio.h>
#include <errno.h>
int main(void)
{
    struct stat buf;
    int r = stat("no_such_file_0113", &buf);
    printf("%d %d\n", r, errno == ENOENT);
    return 0;
}
