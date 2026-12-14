/* b32ld: the command line, reading the files and writing the image. */
#include <stdio.h>
#include <stdlib.h>

#include "link.h"
#include "util.h"

const char *program_name = "b32ld";

static void usage(void) {
    fprintf(stderr, "usage: b32ld [--base ADDR] [--gc-sections] [--map FILE] [-o OUTPUT] FILE...\n");
    exit(2);
}

int main(int argc, char **argv) {
    const char *output = "a.out", *map = NULL;
    unsigned long base = 0, count, i, cap = 0, *image;
    File *files = NULL;
    int n = 0, gc = 0, arg;
    FILE *f;

    for (arg = 1; arg < argc; arg++) {
        char *end;
        if (streq(argv[arg], "--base") && arg + 1 < argc) {
            base = strtoul(argv[++arg], &end, 0);
            if (*end) {
                usage();
            }
        } else if (streq(argv[arg], "--gc-sections")) {
            gc = 1;
        } else if (streq(argv[arg], "--map") && arg + 1 < argc) {
            map = argv[++arg];
        } else if (streq(argv[arg], "-o") && arg + 1 < argc) {
            output = argv[++arg];
        } else if (argv[arg][0] == '-' && argv[arg][1]) {
            usage();
        } else {
            files = grow(files, (unsigned long)n, &cap, sizeof *files);
            files[n].count = read_input(argv[arg], &files[n].members, &files[n].is_archive);
            n++;
        }
    }
    if (n == 0) {
        usage();
    }

    image = link_files(files, n, base, gc, &count);
    f = fopen(output, "wb");
    if (!f) {
        die("cannot write %s", output);
    }
    for (i = 0; i < count; i++) {
        put_word(f, image[i]);
    }
    if (ferror(f) | fclose(f)) {
        die("cannot write %s", output);
    }
    if (map) {
        write_map(map);
    }
    return 0;
}
