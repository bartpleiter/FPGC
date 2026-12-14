#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "util.h"

void die(const char *format, ...) {
    va_list args;
    fprintf(stderr, "%s: ", program_name);
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputc('\n', stderr);
    exit(1);
}

void *xmalloc(unsigned long size) {
    return xrealloc(NULL, size);
}

void *xrealloc(void *p, unsigned long size) {
    p = realloc(p, size ? size : 1);
    if (!p) {
        die("out of memory");
    }
    return p;
}

void *grow(void *items, unsigned long count, unsigned long *cap, unsigned long size) {
    if (count < *cap) {
        return items;
    }
    *cap = *cap ? 2 * *cap : 16;
    return xrealloc(items, *cap * size);
}

char *read_file(const char *path, unsigned long *len) {
    FILE *f = fopen(path, "rb");
    char *bytes = NULL;
    unsigned long cap = 0, got;
    if (!f) {
        die("cannot read %s", path);
    }
    *len = 0;
    do {
        if (*len == cap) {
            cap = cap ? 2 * cap : 65536;
            bytes = xrealloc(bytes, cap + 1);
        }
        got = fread(bytes + *len, 1, cap - *len, f);
        *len += got;
    } while (got > 0);
    fclose(f);
    bytes[*len] = 0;
    return bytes;
}

unsigned long hash(const char *name) {
    unsigned long h = 5381;
    while (*name) {
        h = h * 33 + (unsigned char)*name++;
    }
    return h;
}
