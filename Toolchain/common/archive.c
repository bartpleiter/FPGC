/* Reading an archive, or an object as an archive of one. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "archive.h"
#include "util.h"

/* A member's name: the one in its header, or for "/N" the one at offset N of the long names. */
static const char *member_name(const char *path, char *header, const char *long_names,
                               unsigned long long_size) {
    char *end = header + 16, *name;
    unsigned long at, len = 0;
    while (end > header && end[-1] == ' ') {
        end--;
    }
    *end = 0;
    if (header[0] != '/' || header[1] < '0' || header[1] > '9') {
        if (end > header && end[-1] == '/') {
            end[-1] = 0;
        }
        return header;
    }
    at = strtoul(header + 1, NULL, 10);
    while (long_names && at + len < long_size && long_names[at + len] != '\n') {
        len++;
    }
    if (!long_names || at + len >= long_size || len == 0 || long_names[at + len - 1] != '/') {
        die("%s is damaged: a member name is not in the table", path);
    }
    name = xmalloc(len);
    memcpy(name, long_names + at, len - 1);
    name[len - 1] = 0;
    return name;
}

/* The members of an archive, in order. */
static int read_archive(const char *path, char *bytes, unsigned long n, Member **members) {
    unsigned long at = AR_MAGIC_SIZE, cap = 0, size, i;
    const char *long_names = NULL;
    unsigned long long_size = 0;
    int count = 0;
    *members = NULL;
    while (at < n) {
        char *header = bytes + at;
        if (n - at < AR_HEADER_SIZE || header[58] != '`' || header[59] != '\n') {
            die("%s is damaged: a member header is bad or cut short", path);
        }
        for (size = 0, i = 48; i < 58 && header[i] != ' '; i++) {
            if (header[i] < '0' || header[i] > '9') {
                die("%s is damaged: a member header is bad or cut short", path);
            }
            size = 10 * size + (unsigned long)(header[i] - '0');
        }
        at += AR_HEADER_SIZE;
        if (size > n - at) {
            die("%s is damaged: a member header is bad or cut short", path);
        }
        if (strncmp(header, "// ", 3) == 0) {
            long_names = bytes + at;
            long_size = size;
        } else {
            Member *m;
            char *member_path;
            *members = grow(*members, (unsigned long)count, &cap, sizeof **members);
            m = &(*members)[count++];
            m->name = member_name(path, header, long_names, long_size);
            member_path = xmalloc(strlen(path) + strlen(m->name) + 3);
            sprintf(member_path, "%s(%s)", path, m->name);
            m->path = member_path;
            obj_parse(bytes + at, size, m->path, &m->obj);
        }
        at += size + (size & 1);
    }
    return count;
}

int read_input(const char *path, Member **members, int *is_archive) {
    unsigned long n;
    char *bytes = read_file(path, &n);
    *is_archive = n >= AR_MAGIC_SIZE && memcmp(bytes, AR_MAGIC, AR_MAGIC_SIZE) == 0;
    if (*is_archive) {
        return read_archive(path, bytes, n, members);
    }
    *members = xmalloc(sizeof **members);
    (*members)->name = path;
    (*members)->path = path;
    obj_parse(bytes, n, path, &(*members)->obj);
    return 1;
}
