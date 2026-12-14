/* unistd.c: POSIX.1-2008. readlink fails cleanly: FPGC has no
 * /proc yet, so b32cc/pp.c's search for its own headers finds none (it falls
 * back to the -I paths) until a later step gives it a RAM disk. */
#include <unistd.h>
#include <errno.h>

ssize_t readlink(const char *path, char *buf, size_t bufsiz) {
    (void)path;
    (void)buf;
    (void)bufsiz;
    errno = ENOENT;
    return -1;
}