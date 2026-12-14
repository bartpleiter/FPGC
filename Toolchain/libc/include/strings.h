#ifndef __B32_LIBC_STRINGS_H
#define __B32_LIBC_STRINGS_H
/* strings.h: POSIX.1-2008's case-insensitive comparisons (for Doom). */
#include <stddef.h>
int strcasecmp(const char *a, const char *b);
int strncasecmp(const char *a, const char *b, size_t n);
#endif