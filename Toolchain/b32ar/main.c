/* b32ar: archives of objects.
   b32ar rcs LIB.a FILE.o...   writes LIB.a from the objects, in the order given
   b32ar t LIB.a               lists the members, in order */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../b32as/obj.h"
#include "archive.h"

/* Print the usage and stop with status 2. */
static void usage(void) {
    fprintf(stderr, "usage: b32ar rcs LIB.a FILE.o... | b32ar t LIB.a\n");
    exit(2);
}

/* Print the members of an archive, one name per line. */
static int list(const char *path) {
    int is_archive;
    Member *m;
    unsigned long count, k;
    char err[400];
    if (archive_read_input(path, &is_archive, &m, &count, err, sizeof err)) {
        fprintf(stderr, "b32ar: %s\n", err);
        return 1;
    }
    if (!is_archive) {
        fprintf(stderr, "b32ar: %s is not an archive\n", path);
        members_release(m, count);
        return 1;
    }
    for (k = 0; k < count; k++) {
        printf("%s\n", m[k].name);
    }
    members_release(m, count);
    return 0;
}

/* The program: list an archive, or write one. */
int main(int argc, char **argv) {
    char err[400];
    if (argc == 3 && strcmp(argv[1], "t") == 0) {
        return list(argv[2]);
    }
    if (argc >= 4 && strcmp(argv[1], "rcs") == 0) {
        if (archive_write(argv[2], argv + 3, argc - 3, err, sizeof err)) {
            fprintf(stderr, "b32ar: %s\n", err);
            return 1;
        }
        return 0;
    }
    usage();
    return 2;
}
