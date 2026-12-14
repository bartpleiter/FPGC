#ifndef __B32_LIBC_FCNTL_H
#define __B32_LIBC_FCNTL_H
/* fcntl.h: the open() flags (for Doom's platform files). The numbers
 * are Linux's, as gcc's host gives them. FPGC has no open() yet; the flags
 * are here so the files that use them compile. */
#define O_RDONLY 00
#define O_WRONLY 01
#define O_RDWR   02
#define O_ACCMODE 03
#define O_CREAT  00000100
#define O_EXCL   00000200
#define O_NOCTTY 00000400
#define O_TRUNC  00001000
#define O_APPEND 00002000
#define O_NONBLOCK 00004000
#define O_DSYNC  00010000
#define O_SYNC   01002000
#define O_RSYNC  01002000
#endif