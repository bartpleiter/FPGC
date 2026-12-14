#ifndef __B32_LIBC_ERRNO_H
#define __B32_LIBC_ERRNO_H
extern int errno;
#define ENOENT 2
#define EACCES 13 /* Linux's number, for system() */
#define EEXIST 17 /* Linux's number, for rename over a disk name */
#define EISDIR 21 /* Linux's number, for Doom's m_misc.c */
#define EROFS 30
#define ENOMEM 12 /* the number Linux and cproc's host libc give it */
#define ENAMETOOLONG 36
#define ENOSYS 38
#define EDOM 33
#define ERANGE 34
#define EINVAL 22 /* Linux's number, for signal() on a bad signal */
#define EILSEQ 84
#endif
