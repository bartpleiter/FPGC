#ifndef __B32_LIBC_SYS_STAT_H
#define __B32_LIBC_SYS_STAT_H
/* sys/stat.h: stat() and mkdir() (for Doom). The only filesystem is
 * Doom's read-only RAM disk (libc/disk.c), so a file on it stats as a regular
 * read-only file of its size, and mkdir() and the unlink side of remove()
 * fail the way POSIX says they do on a filesystem that cannot do them:
 * -1 with errno (EROFS, or ENOENT for a name not there). The numbers are
 * Linux's, as gcc's host gives them. */
#include <stddef.h>
#include <sys/types.h>
#define S_IFMT  00170000
#define S_IFDIR 0040000
#define S_IFREG 0100000
#define S_IREAD  0000400
#define S_IWRITE 0000200
#define S_IEXEC  0000100
struct stat {
    dev_t st_dev;
    ino_t st_ino;
    mode_t st_mode;
    nlink_t st_nlink;
    uid_t st_uid;
    gid_t st_gid;
    dev_t st_rdev;
    off_t st_size;
    blkcnt_t st_blkcnt;
    long st_blksize;
};
int stat(const char *path, struct stat *buf);
int mkdir(const char *path, mode_t mode);
#endif