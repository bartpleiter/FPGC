/* b32as: the command line, reading the source and writing the output. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "asm.h"

const char *source_name;

/* Report an error at a line of the source (or about the whole file when line is 0), and
   stop. */
void fail(int line, const char *format, ...) {
    va_list args;
    if (line > 0) {
        fprintf(stderr, "%s:%d: ", source_name, line);
    } else {
        fprintf(stderr, "%s: ", source_name);
    }
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputc('\n', stderr);
    exit(1);
}

/* The memory is never freed: the program ends soon after. */
void *xmalloc(unsigned long size) {
    return xrealloc(NULL, size);
}

void *xrealloc(void *p, unsigned long size) {
    p = realloc(p, size ? size : 1);
    if (!p) {
        fail(0, "out of memory");
    }
    return p;
}

static void usage(void) {
    fprintf(stderr, "usage: b32as [-c] SOURCE OUTPUT [--base ADDR]\n");
    exit(2);
}

/* The whole source file, as one string. */
static char *read_source(const char *path) {
    FILE *f = fopen(path, "rb");
    char *text = NULL;
    unsigned long len = 0, cap = 0, got;
    if (!f) {
        fail(0, "cannot read the file");
    }
    for (;;) {
        if (len == cap) {
            cap = cap ? 2 * cap : 65536;
            text = xrealloc(text, cap + 1);
        }
        got = fread(text + len, 1, cap - len, f);
        if (got == 0) {
            break;
        }
        len += got;
    }
    fclose(f);
    text[len] = 0;
    if (strlen(text) != len) {
        fail(0, "the file has a NUL byte, so it isn't text");
    }
    return text;
}

/* Write the image: the words of the sections in the order that encode laid them out in. */
static void write_image(const char *path, const Object *o) {
    FILE *f = fopen(path, "wb");
    unsigned long i, k;
    int kind, ok = f != NULL;
    for (kind = SEC_TEXT; kind <= SEC_BSS; kind++) {
        for (i = 0; ok && i < o->nsections; i++) {
            if (o->sections[i].kind != kind) {
                continue;
            }
            for (k = 0; ok && k < o->sections[i].size / 4; k++) {
                ok = obj_put_word(f, o->sections[i].words[k]);
            }
        }
    }
    if (!f || fclose(f) != 0 || !ok) {
        fail(0, "cannot write %s", path);
    }
}

int main(int argc, char **argv) {
    const char *output = NULL;
    long long base = 0;
    int i, has_base = 0;
    char err[300];
    Program p;

    memset(&p, 0, sizeof p);
    for (i = 1; i < argc; i++) {
        if (streq(argv[i], "-c")) {
            p.object = 1;
        } else if (streq(argv[i], "--base")) {
            if (i + 1 == argc || !parse_number(argv[i + 1], &base)) {
                usage();
            }
            has_base = 1;
            i++;
        } else if (!source_name) {
            source_name = argv[i];
        } else if (!output) {
            output = argv[i];
        } else {
            usage();
        }
    }
    if (!output) {
        usage();
    }
    if (p.object && has_base) {
        fprintf(stderr, "b32as: --base can't be used with -c: b32ld gives an object its address\n");
        exit(2);
    }

    parse(read_source(source_name), &p);
    encode(&p, base);
    if (!p.object) {
        write_image(output, &p.obj);
    } else if (obj_write(output, &p.obj, err, sizeof err)) {
        fail(0, "%s", err);
    }
    return 0;
}
