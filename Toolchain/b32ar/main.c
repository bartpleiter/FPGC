/* b32ar, the archiver.
     b32ar rc LIB.a FILE.o...    write LIB.a with the objects, in that order
     b32ar t LIB.a               list the members, in order */
#include <stdio.h>
#include <stdlib.h>

#include "archive.h"
#include "util.h"

/* The longest member name that fits in its header, with the "/" after it. */
#define SHORT_NAME_MAX 15

const char *program_name = "b32ar";

/* An object to put in the archive: its bytes, and its name in the header. */
typedef struct {
    char *bytes;
    unsigned long size;
    char header_name[20];
} Input;

static void usage(void) {
    fprintf(stderr, "usage: b32ar rc LIB.a FILE.o... | b32ar t LIB.a\n");
    exit(2);
}

static void list(const char *path) {
    Member *members;
    int is_archive, count = read_input(path, &members, &is_archive), i;
    if (!is_archive) {
        die("%s is not an archive", path);
    }
    for (i = 0; i < count; i++) {
        printf("%s\n", members[i].name);
    }
}

/* A member header. Date, owner and group are 0, so that the same objects give the same
   archive. */
static void put_header(FILE *f, const char *name, unsigned long size, const char *mode) {
    fprintf(f, "%-16s%-12s%-6s%-6s%-8s%-10lu`\n", name, "0", "0", "0", mode, size);
}

/* Write the bytes of a member, padded to an even size. */
static void put_bytes(FILE *f, const char *bytes, unsigned long size) {
    fwrite(bytes, 1, size, f);
    if (size & 1) {
        fputc('\n', f);
    }
}

static void write_archive(const char *path, char **files, int n) {
    Input *in = xmalloc((unsigned long)n * sizeof *in);
    char *long_names = xmalloc(1);
    unsigned long long_size = 0;
    Object obj;
    int i;
    FILE *f;

    /* Read the objects, and give a name that is too long for its header a place in "//". */
    for (i = 0; i < n; i++) {
        const char *slash = strrchr(files[i], '/'), *name = slash ? slash + 1 : files[i];
        unsigned long len = strlen(name);
        in[i].bytes = read_file(files[i], &in[i].size);
        obj_parse(in[i].bytes, in[i].size, files[i], &obj);
        if (len <= SHORT_NAME_MAX) {
            sprintf(in[i].header_name, "%s/", name);
        } else {
            sprintf(in[i].header_name, "/%lu", long_size);
            long_names = xrealloc(long_names, long_size + len + 2);
            sprintf(long_names + long_size, "%s/\n", name);
            long_size += len + 2;
        }
    }

    f = fopen(path, "wb");
    if (!f) {
        die("cannot write %s", path);
    }
    fputs(AR_MAGIC, f);
    if (long_size) {
        put_header(f, "//", long_size, "0");
        put_bytes(f, long_names, long_size);
    }
    for (i = 0; i < n; i++) {
        put_header(f, in[i].header_name, in[i].size, "100644");
        put_bytes(f, in[i].bytes, in[i].size);
    }
    if (ferror(f) | fclose(f)) {
        die("cannot write %s", path);
    }
}

int main(int argc, char **argv) {
    if (argc == 3 && streq(argv[1], "t")) {
        list(argv[2]);
    } else if (argc >= 4 && streq(argv[1], "rc")) {
        write_archive(argv[2], argv + 3, argc - 3);
    } else {
        usage();
    }
    return 0;
}
