/* disk.c: the RAM disk, which a test runner can put at 0x03000000 to pass files and
   arguments: magic 0x4B534944, argc, argv strings, nfiles, then name, size, bytes (word-padded). Without the magic the program sees argc 0, argv empty. */
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#define DISK ((unsigned *)0x03000000u)
#define DISK_MAGIC 0x4B534944u
int __b32_disk_present(void) {
    return *DISK == DISK_MAGIC;
}
static char *__b32_noargv[1]; /* {NULL}, zero-initialized */
int __b32_disk_argc(void) {
    return __b32_disk_present() ? (int)DISK[1] : 0;
}
/* hashed once (the disk is fixed); the walk below is the no-memory fallback */
struct dent { const char *name; const unsigned char *data; unsigned size; struct dent *hnext; };
static struct dent *dtab[256];
static int dbuilt; /* 0: not yet, 1: dtab holds the disk, 2: no memory, walk */

static unsigned dhash(const char *s) {
    unsigned h = 2166136261u;
    for (; *s; s++) h = (h ^ (unsigned char)*s) * 16777619u;
    return h;
}

static void dbuild(void) {
    unsigned argc = DISK[1], nfiles, i;
    char *p = (char *)(DISK + 2);
    for (i = 0; i < argc; i++) {
        while (*p)
            p++;
        p++;
    }
    p = (char *)(((unsigned)p + 3u) & ~3u);
    nfiles = *(unsigned *)p, p += 4;
    for (i = 0; i < nfiles; i++) {
        unsigned namelen = *(unsigned *)p;
        char *fname = p + 4;
        unsigned long next = (unsigned long)(fname + ((namelen + 1u + 3u) & ~3u));
        unsigned datasize = *(unsigned *)next, h = dhash(fname) & 255;
        struct dent *d = malloc(sizeof *d);
        if (!d) { dbuilt = 2; return; } /* no memory: the walk below finds files too */
        d->name = fname, d->data = (const unsigned char *)(next + 4), d->size = datasize;
        d->hnext = dtab[h], dtab[h] = d;
        p = (char *)next + 4 + ((datasize + 3u) & ~3u);
    }
    dbuilt = 1;
}

const unsigned char *__b32_disk_lookup(const char *name, size_t *size) {
    unsigned argc, nfiles, i;
    char *p;
    if (!__b32_disk_present())
        return 0;
    if (!dbuilt)
        dbuild();
    if (dbuilt == 1) {
        struct dent *d = dtab[dhash(name) & 255];
        for (; d; d = d->hnext)
            if (!strcmp(d->name, name)) {
                *size = d->size;
                return d->data;
            }
        return 0;
    }
    argc = DISK[1];
    p = (char *)(DISK + 2);
    for (i = 0; i < argc; i++) {
        while (*p)
            p++;
        p++;
    }
    p = (char *)(((unsigned)p + 3u) & ~3u); /* the argv blob is padded as a whole */
    nfiles = *(unsigned *)p;
    p += 4;
    for (i = 0; i < nfiles; i++) {
        unsigned namelen = *(unsigned *)p;
        char *fname = p + 4;
        unsigned long next = (unsigned long)(fname + ((namelen + 1u + 3u) & ~3u));
        unsigned long datasize = *(unsigned *)next;
        if (!strcmp(fname, name)) {
            *size = (size_t)datasize;
            return (const unsigned char *)(next + 4);
        }
        p = (char *)next + 4 + ((datasize + 3u) & ~3u);
    }
    return 0;
}
/* os.path.normpath into out: collapses "//", drops ".", resolves "..". */
char *__b32_normpath(const char *path, char *out, size_t n) {
    size_t marks[128], len = 0;
    int nm = 0, abs = *path == '/';
    while (*path) {
        const char *s;
        size_t cl;
        while (*path == '/')
            path++;
        if (!*path)
            break;
        s = path;
        while (*path && *path != '/')
            path++;
        cl = (size_t)(path - s);
        if (cl == 1 && s[0] == '.')
            continue;
        if (cl == 2 && s[0] == '.' && s[1] == '.') {
            if (nm) {
                len = marks[--nm]; /* pop the last component */
                continue;
            }
            if (!abs) {
                if (len + 3 > n)
                    return 0;
                if (len)
                    out[len++] = '/';
                out[len++] = '.';
                out[len++] = '.';
                continue;
            }
            continue; /* ".." at the root stays the root */
        }
        if (nm == (int)(sizeof marks / sizeof *marks))
            return 0;
        marks[nm++] = len;
        if (len) {
            if (len + 1 >= n)
                return 0;
            out[len++] = '/';
        }
        if (len + cl >= n)
            return 0;
        memcpy(out + len, s, cl);
        len += cl;
    }
    if (abs) {
        if (len + 2 > n)
            return 0;
        memmove(out + 1, out, len);
        out[0] = '/';
        len++;
    }
    if (!len) {
        if (n < 2)
            return 0;
        out[0] = '.';
        len = 1;
    }
    out[len] = 0;
    return out;
}
char **__b32_disk_argv(void) {
    unsigned argc, i;
    char *p;
    char **v;
    if (!__b32_disk_present())
        return __b32_noargv;
    argc = DISK[1];
    v = malloc((size_t)(argc + 1) * sizeof *v);
    if (!v)
        return __b32_noargv;
    p = (char *)(DISK + 2);
    for (i = 0; i < argc; i++) { /* the strings are packed, NUL-terminated */
        v[i] = p;
        while (*p)
            p++;
        p++;
    }
    v[argc] = NULL;
    return v;
}