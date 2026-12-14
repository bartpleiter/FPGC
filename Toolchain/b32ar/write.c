/* b32ar's writer. An archive is "!<arch>" and a newline, then the symbol index (the member
   named "/": a big-endian count, a big-endian member offset per global name, the names), then
   each object as a member with a 60-byte header. Members are padded to an even size. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../b32as/obj.h"
#include "archive.h"

/* The longest member name that the header holds, without its slash. A longer name goes to the
   "//" table (the GNU form). */
#define NAME_MAX_LEN 15

/* The file name of a path: what follows its last slash. */
static const char *base_name(const char *path) {
    const char *s = strrchr(path, '/');
    return s ? s + 1 : path;
}

/* Write a number as 4 big-endian bytes. Returns 1 on success. */
static int put_be(FILE *f, unsigned long v) {
    unsigned char b[4];
    b[0] = (unsigned char)((v >> 24) & 0xFF);
    b[1] = (unsigned char)((v >> 16) & 0xFF);
    b[2] = (unsigned char)((v >> 8) & 0xFF);
    b[3] = (unsigned char)(v & 0xFF);
    return fwrite(b, 1, 4, f) == 4;
}

/* Write a member header: the name (16 characters, with its slash), the date, owner and mode
   (fixed: 0 and 100644), and the size. */
static void put_header(FILE *f, const char *name, unsigned long size, const char *mode) {
    fprintf(f, "%-16s%-12s%-6s%-6s%-8s%-10lu`\n", name, "0", "0", "0", mode, size);
}

/* The number of global names that the objects define, and the bytes of the names with their
   NULs (the string table of the index). */
static void count_names(const Object *objs, int n, unsigned long *count, unsigned long *strbytes) {
    int i;
    *count = 0;
    *strbytes = 0;
    for (i = 0; i < n; i++) {
        unsigned long j;
        for (j = 0; j < objs[i].nsymbols; j++) {
            const ObjSymbol *s = &objs[i].symbols[j];
            if (s->global && s->section != OBJ_UNDEF) {
                (*count)++;
                *strbytes += strlen(s->name) + 1;
            }
        }
    }
}

/* Write the index member: its header, the count, the offsets, and the names. offsets holds the
   header offset of each member. */
static void put_index(FILE *f, const Object *objs, int n, const unsigned long *offsets,
                      unsigned long count, unsigned long strbytes) {
    int i;
    unsigned long size = 4 + 4 * count + strbytes;
    put_header(f, "/", size, "0");
    put_be(f, count);
    for (i = 0; i < n; i++) {
        unsigned long j;
        for (j = 0; j < objs[i].nsymbols; j++) {
            if (objs[i].symbols[j].global && objs[i].symbols[j].section != OBJ_UNDEF) {
                put_be(f, offsets[i]);
            }
        }
    }
    for (i = 0; i < n; i++) {
        unsigned long j;
        for (j = 0; j < objs[i].nsymbols; j++) {
            const ObjSymbol *s = &objs[i].symbols[j];
            if (s->global && s->section != OBJ_UNDEF) {
                fwrite(s->name, 1, strlen(s->name) + 1, f);
            }
        }
    }
    if (size & 1) {
        fputc('\n', f);
    }
}

/* Write the archive. Each object is read twice: for its names (obj_read) and its bytes. */
int archive_write(const char *out, char **files, int nfiles, char *err, unsigned long errlen) {
    unsigned char **bytes = calloc(nfiles + 1, sizeof *bytes);
    unsigned long *len = calloc(nfiles + 1, sizeof *len);
    unsigned long *offsets = calloc(nfiles + 1, sizeof *offsets);
    char **names = calloc(nfiles + 1, sizeof *names);
    Object *objs = calloc(nfiles + 1, sizeof *objs);
    unsigned long count = 0, strbytes = 0, pos, tab_len = 0;
    unsigned long index_size;
    char *table = NULL;
    int i, ok = 1, failed = 0;
    FILE *f;

    for (i = 0; i < nfiles && ok; i++) {
        const char *base = base_name(files[i]);
        if (obj_read(files[i], &objs[i], err, errlen)) {
            ok = 0;
        } else {
            bytes[i] = obj_read_bytes(files[i], &len[i]);
            if (!bytes[i]) {
                snprintf(err, errlen, "cannot read %s", files[i]);
                ok = 0;
            }
            names[i] = malloc(strlen(base) + 2);
            sprintf(names[i], "%s/", base);
            if (strlen(names[i]) - 1 > NAME_MAX_LEN) {
                tab_len += strlen(names[i]) + 1;
            }
        }
    }
    if (ok) {
        /* A long name goes to the "//" table, as its text, "/" and a newline; its header name is
           "/" and its offset in the table. */
        if (tab_len) {
            char *t = table = malloc(tab_len);
            for (i = 0; i < nfiles; i++) {
                size_t l = strlen(names[i]);
                if (l - 1 > NAME_MAX_LEN) {
                    char num[24];
                    sprintf(num, "/%lu", (unsigned long)(t - table));
                    memcpy(t, names[i], l);
                    t[l] = '\n';
                    t += l + 1;
                    free(names[i]);
                    names[i] = malloc(strlen(num) + 1);
                    strcpy(names[i], num);
                }
            }
        }
        count_names(objs, nfiles, &count, &strbytes);
        index_size = 4 + 4 * count + strbytes;
        pos = 8 + 60 + index_size + (index_size & 1);
        if (tab_len) {
            pos += 60 + tab_len + (tab_len & 1);
        }
        for (i = 0; i < nfiles; i++) {
            offsets[i] = pos;
            pos += 60 + len[i] + (len[i] & 1);
        }
        f = fopen(out, "wb");
        if (!f) {
            snprintf(err, errlen, "cannot write %s", out);
            ok = 0;
        } else {
            fwrite(AR_MAGIC, 1, AR_MAGIC_BYTES, f);
            put_index(f, objs, nfiles, offsets, count, strbytes);
            if (tab_len) {
                put_header(f, "//", tab_len, "0");
                fwrite(table, 1, tab_len, f);
                if (tab_len & 1) {
                    fputc('\n', f);
                }
            }
            for (i = 0; i < nfiles; i++) {
                put_header(f, names[i], len[i], "100644");
                fwrite(bytes[i], 1, len[i], f);
                if (len[i] & 1) {
                    fputc('\n', f);
                }
            }
            failed = ferror(f);
            if (fclose(f) != 0 || failed) {
                snprintf(err, errlen, "cannot write %s", out);
                ok = 0;
            }
        }
    }
    for (i = 0; i < nfiles; i++) {
        free(bytes[i]);
        free(names[i]);
        obj_release(&objs[i]);
    }
    free(table);
    free(bytes);
    free(len);
    free(offsets);
    free(names);
    free(objs);
    return !ok;
}
