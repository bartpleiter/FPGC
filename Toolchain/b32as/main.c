/* b32as: the command line. b32as [-c] SOURCE OUTPUT [--base ADDR]. Without -c the output is
   the image, as b32asm writes it (the sections of the directives laid out at the base). With
   -c it is an object file for b32ld. The output is written only when
   the source assembles. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "asm.h"

/* Print the usage and stop with status 2. */
static void usage(void) {
    fprintf(stderr, "usage: b32as [-c] SOURCE OUTPUT [--base ADDR]\n");
    exit(2);
}

/* Write the image: the sections in the order text, rodata, data, bss, as little-endian words. */
static void write_image(const char *path, const Object *o) {
    FILE *f = fopen(path, "wb");
    int kind;
    unsigned long i, k;
    if (!f) {
        fail(0, "cannot write the output file");
    }
    for (kind = SEC_TEXT; kind <= SEC_BSS; kind++) {
        for (i = 0; i < o->nsections; i++) {
            const ObjSection *s = &o->sections[i];
            if (s->kind != kind) {
                continue;
            }
            for (k = 0; k < s->size / 4; k++) {
                if (!OBJ_PUT_WORD(f, s->words[k])) {
                    fclose(f);
                    fail(0, "cannot write the output file");
                }
            }
        }
    }
    if (fclose(f) != 0) {
        fail(0, "cannot write the output file");
    }
}

/* Write the object file, or fail with its message. */
static void write_object(const char *path, const Object *o) {
    char err[300];
    if (obj_write(path, o, err, sizeof err)) {
        fail(0, err);
    }
}

/* The program: place (pass 1), encode (pass 2, the source read again), write. */
int main(int argc, char **argv) {
    const char *src = NULL, *dst = NULL;
    long long base = 0;
    int object = 0, based = 0;
    Unit u;
    int i, npos = 0;

    for (i = 1; i < argc; i++) {
        if (SAME(argv[i], "--base")) {
            if (i + 1 >= argc || !parse_number(argv[i + 1], &base)) {
                usage();
            }
            based = 1;
            i++;
        } else if (SAME(argv[i], "-c")) {
            object = 1;
        } else if (npos == 0) {
            src = argv[i];
            npos++;
        } else if (npos == 1) {
            dst = argv[i];
            npos++;
        } else {
            usage();
        }
    }
    if (!src || !dst) {
        usage();
    }
    if (object && based) {
        fprintf(stderr, "b32as: --base is not allowed with -c: an object has no addresses, b32ld gives them\n");
        return 2;
    }
    source_name = src;
    memset(&u, 0, sizeof u);
    place(src, &u, 1);
    encode_begin(&u, object, base);
    place(src, &u, 2);
    encode_end(&u, object);
    if (object) {
        write_object(dst, &u.obj);
    } else {
        write_image(dst, &u.obj);
    }
    obj_release(&u.obj);
    release_all();
    return 0;
}
