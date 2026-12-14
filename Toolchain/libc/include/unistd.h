#ifndef __B32_LIBC_UNISTD_H
#define __B32_LIBC_UNISTD_H
/* unistd.h: POSIX.1-2008. So far only what b32cc/pp.c needs to
 * find its own headers: readlink("/proc/self/exe"). FPGC has no /proc yet,
 * so readlink fails cleanly (-1, errno ENOENT) until a later step gives it
 * a RAM disk; the other POSIX declarations come with it. */
#include <stddef.h>
typedef int ssize_t;
ssize_t readlink(const char *path, char *buf, size_t bufsiz);
#endif