/* files.c: stat() and mkdir() (for Doom). The only filesystem is the
 * read-only RAM disk (disk.c): a name on it is a plain read-only file, so
 * stat() says so; anything else is ENOENT. There are no directories to make,
 * so mkdir() fails the way a read-only filesystem fails it: -1 with EROFS. */
#include <sys/stat.h>
#include <sys/types.h>
#include <errno.h>
#include <stddef.h>

extern const unsigned char *__b32_disk_lookup(const char *name, size_t *sizep);

int stat(const char *path, struct stat *buf)
{
    size_t size;
    const unsigned char *data = __b32_disk_lookup(path, &size);
    if (!data) {
        errno = ENOENT;
        return -1;
    }
    buf->st_dev = 0;
    buf->st_ino = 0;
    buf->st_mode = S_IFREG | S_IREAD;
    buf->st_nlink = 1;
    buf->st_uid = 0;
    buf->st_gid = 0;
    buf->st_rdev = 0;
    buf->st_size = (off_t)size;
    buf->st_blkcnt = 0;
    buf->st_blksize = 512;
    return 0;
}

int mkdir(const char *path, mode_t mode)
{
    (void)path;
    (void)mode;
    errno = EROFS;
    return -1;
}