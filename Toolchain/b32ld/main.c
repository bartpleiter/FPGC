/* b32ld: the command line. b32ld [--base ADDR] [--gc-sections] [--map FILE] [-o OUTPUT] FILE...
   The files are objects or archives, linked in the order given into an image (default output
   a.out, default base 0). The output is written only when the link succeeds, and so is the map
   (--map), which lists the addresses of the image. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "link.h"
#include "../b32ar/archive.h"

/* Print the usage and stop with status 2. */
static void usage(void) {
    fprintf(stderr, "usage: b32ld [--base ADDR] [--gc-sections] [--map FILE] [-o OUTPUT] FILE...\n");
    exit(2);
}

/* Append the members of one file to all (*n of them, room for *cap). An object's members have
   group 0; an archive's have the number of the archive (*archives counts them). Returns 0, or 1
   with a message in err. */
static int add_file(const char *path, unsigned long *archives, Member **all, unsigned long *n,
                    unsigned long *cap, char *err, unsigned long errlen) {
    int is_archive;
    Member *m;
    unsigned long count, k, group = 0;
    if (archive_read_input(path, &is_archive, &m, &count, err, errlen)) {
        return 1;
    }
    if (is_archive) {
        group = ++*archives;
    }
    for (k = 0; k < count; k++) {
        *all = obj_room(*all, *n, cap, sizeof **all);
        (*all)[*n] = m[k];
        (*all)[*n].group = group;
        (*n)++;
    }
    free(m);
    return 0;
}

/* The program: read the files, link them, write the image. */
int main(int argc, char **argv) {
    const char *out = "a.out", *map_path = NULL;
    char *map = NULL;
    unsigned long base = 0, count = 0, *words = NULL;
    unsigned long n = 0, cap = 0, archives = 0;
    Member *all = NULL;
    int gc = 0, argi, nfiles = 0, status = 0;
    char err[400];

    for (argi = 1; argi < argc; argi++) {
        char *end;
        if (strcmp(argv[argi], "--base") == 0 && argi + 1 < argc) {
            base = strtoul(argv[++argi], &end, 0);
            if (*end) {
                usage();
            }
        } else if (strcmp(argv[argi], "--gc-sections") == 0) {
            gc = 1;
        } else if (strcmp(argv[argi], "--map") == 0 && argi + 1 < argc) {
            map_path = argv[++argi];
        } else if (strcmp(argv[argi], "-o") == 0 && argi + 1 < argc) {
            out = argv[++argi];
        } else if (argv[argi][0] == '-' && argv[argi][1]) {
            usage();
        } else {
            nfiles++;
            if (add_file(argv[argi], &archives, &all, &n, &cap, err, sizeof err)) {
                fprintf(stderr, "b32ld: %s\n", err);
                members_release(all, n);
                return 1;
            }
        }
    }
    if (nfiles == 0) {
        usage();
    }
    if (link_inputs(all, (int)n, base, gc, map_path != NULL, &words, &count, &map, err, sizeof err)) {
        fprintf(stderr, "b32ld: %s\n", err);
        members_release(all, n);
        return 1;
    }
    members_release(all, n);
    {
        FILE *f = fopen(out, "wb");
        unsigned long k;
        int ok = f != NULL;
        for (k = 0; ok && k < count; k++) {
            ok = obj_put_word(f, words[k]);
        }
        if (f && fclose(f) != 0) {
            ok = 0;
        }
        free(words);
        if (!ok) {
            fprintf(stderr, "b32ld: cannot write %s\n", out);
            status = 1;
        }
        if (ok && map_path) {
            FILE *m = fopen(map_path, "wb");
            int mok = m != NULL;
            if (mok) {
                mok = fputs(map, m) != EOF;
            }
            if (m && fclose(m) != 0) {
                mok = 0;
            }
            if (!mok) {
                fprintf(stderr, "b32ld: cannot write %s\n", map_path);
                status = 1;
            }
        }
    }
    free(map);
    return status;
}
