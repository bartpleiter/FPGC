#ifndef __B32_LIBC_SYS_TYPES_H
#define __B32_LIBC_SYS_TYPES_H
/* sys/types.h: the type POSIX's stat family needs (for Doom). time_t
 * comes from time.h, which already typedefs it. */
#include <time.h>
typedef unsigned int mode_t;
typedef unsigned int uid_t;
typedef unsigned int gid_t;
typedef unsigned int nlink_t;
typedef long off_t;
typedef unsigned long dev_t;
typedef unsigned long ino_t;
typedef long blksize_t;
typedef long blkcnt_t;
typedef long suseconds_t;
#endif