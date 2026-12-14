/* The archive reader of b32ar and b32ld. The "//" table comes before the members (GNU form), so
   one pass names every member. Other inputs go to obj_read_file. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "archive.h"

#define HEADER 60

/* The header at pos: its name (raw, 17 bytes, no trailing spaces) and its size. Returns 0, or 1
   when it is not a header or its size runs past the end. */
static int header(const unsigned char *buf, unsigned long n, unsigned long pos, char *raw,
                  unsigned long *size) {
    unsigned long i, v = 0, len = 16;
    if (n - pos < HEADER || buf[pos + 58] != '`' || buf[pos + 59] != '\n') {
        return 1;
    }
    memcpy(raw, buf + pos, 16);
    while (len > 0 && raw[len - 1] == ' ') {
        len--;
    }
    raw[len] = 0;
    for (i = 48; i < 58; i++) {
        if (buf[pos + i] != ' ') {
            if (buf[pos + i] < '0' || buf[pos + i] > '9') {
                return 1;
            }
            v = v * 10 + (buf[pos + i] - '0');
        }
    }
    if (v > n - pos - HEADER) {
        return 1;
    }
    *size = v;
    return 0;
}

/* The big-endian number at p, of 4 bytes. */
static unsigned long be32(const unsigned char *p) {
    return ((unsigned long)p[0] << 24) | ((unsigned long)p[1] << 16) | ((unsigned long)p[2] << 8) |
           (unsigned long)p[3];
}

/* The symbol index (size bytes at p, in a file of n bytes) is well formed when its count fits and
   its offsets are inside the file. */
static int index_ok(const unsigned char *p, unsigned long size, unsigned long n) {
    unsigned long i, count;
    if (size < 4 || be32(p) > (size - 4) / 4) {
        return 0;
    }
    count = be32(p);
    for (i = 0; i < count; i++) {
        unsigned long off = be32(p + 4 + 4 * i);
        if (off >= n || n - off < HEADER) {
            return 0;
        }
    }
    return 1;
}

/* A member's name, as a new string: for "/N", the text at offset N of the table, up to its "/" and
   newline; otherwise the name without its slash. NULL when the table does not hold it. */
static char *member_name(const char *raw, const unsigned char *tab, unsigned long tab_len) {
    char *name;
    unsigned long k = 0, off;
    if (raw[0] != '/' || raw[1] < '0' || raw[1] > '9') {
        name = malloc(strlen(raw) + 1);
        if (name) {
            strcpy(name, raw);
            if (*raw && raw[strlen(raw) - 1] == '/') {
                name[strlen(raw) - 1] = 0;
            }
        }
        return name;
    }
    off = strtoul(raw + 1, NULL, 10);
    if (!tab || off >= tab_len) {
        return NULL;
    }
    while (off + k < tab_len && tab[off + k] != '\n') {
        k++;
    }
    if (off + k >= tab_len || k == 0 || tab[off + k - 1] != '/') {
        return NULL;
    }
    name = malloc(k);
    if (name) {
        memcpy(name, tab + off, k - 1);
        name[k - 1] = 0;
    }
    return name;
}

/* Read the members of an archive, in order; the index and the table are checked and skipped.
   Returns 0, or 1 with a message in err (then nothing is left allocated). */
static int read_members(const char *path, const unsigned char *buf, unsigned long n, Member **out,
                        unsigned long *count, char *err, unsigned long errlen) {
    unsigned long pos = 8, cap = 0, k = 0, tab_len = 0, size;
    const unsigned char *tab = NULL;
    Member *ms = NULL;
    char raw[17];
    while (pos < n) {
        if (header(buf, n, pos, raw, &size)) {
            snprintf(err, errlen, "%s: a member header is bad or cut short", path);
            break;
        }
        if (strcmp(raw, "//") == 0) {
            tab = buf + pos + HEADER;
            tab_len = size;
        } else if (strcmp(raw, "/") == 0) {
            if (!index_ok(buf + pos + HEADER, size, n)) {
                snprintf(err, errlen, "%s: the symbol index is damaged", path);
                break;
            }
        } else {
            Member *m;
            ms = obj_room(ms, k, &cap, sizeof *ms);
            m = &ms[k];
            m->name = member_name(raw, tab, tab_len);
            m->path = m->name ? malloc(strlen(path) + strlen(m->name) + 3) : NULL;
            if (!m->path) {
                snprintf(err, errlen, "%s: a member name is not in the table", path);
                free(m->name);
                break;
            }
            sprintf(m->path, "%s(%s)", path, m->name);
            m->group = 0;
            if (obj_parse(buf + pos + HEADER, size, m->path, 1, &m->obj, err, errlen)) {
                free(m->name);
                free(m->path);
                break;
            }
            k++;
        }
        pos += HEADER + size + (size & 1);
    }
    if (pos < n) {
        members_release(ms, k);
        return 1;
    }
    *out = ms;
    *count = k;
    return 0;
}

int archive_read_input(const char *path, int *is_archive, Member **members, unsigned long *count,
                       char *err, unsigned long errlen) {
    unsigned long n = 0;
    unsigned char *buf = obj_read_bytes(path, &n);
    int failed;
    *members = NULL;
    *count = 0;
    *is_archive = buf && n >= AR_MAGIC_BYTES && memcmp(buf, AR_MAGIC, AR_MAGIC_BYTES) == 0;
    if (!*is_archive) {
        free(buf);
        return obj_read_file(path, is_archive, members, count, err, errlen);
    }
    failed = read_members(path, buf, n, members, count, err, errlen);
    free(buf);
    return failed;
}
