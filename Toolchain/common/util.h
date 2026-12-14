/* What every tool of the toolchain needs. A tool reports an error and stops with die, which
   starts the message with the tool's name: each tool defines program_name. The memory is never
   freed, as each tool ends soon after its work. */
#ifndef B32_UTIL_H
#define B32_UTIL_H

#include <string.h>

#define streq(a, b) (strcmp((a), (b)) == 0)

extern const char *program_name;

void die(const char *format, ...);
void *xmalloc(unsigned long size);
void *xrealloc(void *p, unsigned long size);

/* Make room for item number count in an array of size-byte items that has room for *cap.
   Returns the array, which may have moved. */
void *grow(void *items, unsigned long count, unsigned long *cap, unsigned long size);

/* The whole file, with a NUL after its len bytes. */
char *read_file(const char *path, unsigned long *len);

/* A hash of a name, for the tables of names (djb2). */
unsigned long hash(const char *name);

#endif
