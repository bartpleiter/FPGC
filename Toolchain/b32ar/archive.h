/* b32ar's writer, and the reader of its inputs (an archive in either name form). */
#ifndef B32AR_ARCHIVE_H
#define B32AR_ARCHIVE_H

#include "../b32as/obj.h"

/* Write the archive out from the object files (files, nfiles of them, in that order). A name of
   more than 15 characters goes to the "//" table. Returns 0, or 1 with a message in err. */
int archive_write(const char *out, char **files, int nfiles, char *err, unsigned long errlen);

/* Read an object or an archive, as obj_read_file does, with long names in the "//" table. */
int archive_read_input(const char *path, int *is_archive, Member **members, unsigned long *count,
                       char *err, unsigned long errlen);

#endif
