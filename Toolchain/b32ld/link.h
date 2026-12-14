/* b32ld, the linker. It works in these steps:

   main.c   the command line, reading the files and writing the image and the map
   link.c   choosing the objects, keeping the sections that are reached (--gc-sections),
            laying them out, and filling in the relocations */
#ifndef B32LD_LINK_H
#define B32LD_LINK_H

#include "archive.h"

/* A file of the command line: one object, or an archive of them. */
typedef struct {
    Member *members;
    int count;
    int is_archive;
} File;

/* Link the files into an image at base. Returns its words, (*count of them). */
unsigned long *link_files(const File *files, int n, unsigned long base, int gc,
                          unsigned long *count);

/* Write the map of the image that link_files made: a line per section and per symbol. */
void write_map(const char *path);

#endif
