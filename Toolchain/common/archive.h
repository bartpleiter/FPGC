/* The archive of objects, in the usual ar format: b32ar writes it and b32ld takes from it the
   members that a program needs. It has no symbol index, as b32ld goes through the members.

     "!<arch>" and a newline
     the member "//"   only when a member's name is longer than 15 characters: those names,
                       each ending in "/" and a newline
     the objects       each a member

   A member is a 60-byte header (the name ending in "/", or "/" and an offset in "//"; the date,
   owner, group and mode; the size in decimal; "`" and a newline), then its bytes, padded to
   an even size with a newline. */
#ifndef B32_ARCHIVE_H
#define B32_ARCHIVE_H

#include "obj.h"

#define AR_MAGIC "!<arch>\n"
#define AR_MAGIC_SIZE 8
#define AR_HEADER_SIZE 60

/* An object read from a file, or from a member of an archive. path is what messages show:
   the file, or "lib.a(name.o)" for a member. */
typedef struct {
    const char *name;
    const char *path;
    Object obj;
} Member;

/* Read a file that is an object or an archive. An archive gives its objects in order, an
   object file one. Returns the count. */
int read_input(const char *path, Member **members, int *is_archive);

#endif
