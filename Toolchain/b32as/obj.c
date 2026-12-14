/* B32O: the object file, read and written. Used by b32as (-c) and
   by b32ld. Everything is little-endian 32-bit words; the offsets are bytes from the start. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "obj.h"

#define MAGIC 0x4F323342UL
#define VERSION 1UL
#define HEADER_BYTES 32UL
#define SECTION_BYTES 16UL
#define SYMBOL_BYTES 16UL
#define RELOC_BYTES 20UL

/* The string table while it is written: the names, NUL-terminated, one after another. */
typedef struct {
    char *buf;
    unsigned long len, cap;
} StrTab;

/* Add a name to the table; returns its offset. */
static unsigned long add_name(StrTab *t, const char *name) {
    unsigned long n = strlen(name) + 1, off = t->len, i;
    while (t->len + n > t->cap) { /* room for the whole name at once */
        t->buf = obj_room(t->buf, t->cap, &t->cap, 1);
    }
    for (i = 0; i < n; i++) {
        t->buf[off + i] = name[i];
    }
    t->len = off + n;
    return off;
}

/* Make room for one more item at index count of an array of `size`-byte items. */
void *obj_room(void *items, unsigned long count, unsigned long *cap, unsigned long size) {
    unsigned long n;
    void *p;
    if (count < *cap) {
        return items;
    }
    n = *cap ? 4 * *cap : 16;
    p = realloc(items, n * size);
    if (!p) {
        fprintf(stderr, "b32o: out of memory\n");
        exit(1);
    }
    *cap = n;
    return p;
}

/* Write one word, little-endian. */
int obj_put_word(FILE *f, unsigned long w) {
    return fputc((int)(w & 0xFF), f) != EOF && fputc((int)((w >> 8) & 0xFF), f) != EOF &&
           fputc((int)((w >> 16) & 0xFF), f) != EOF && fputc((int)((w >> 24) & 0xFF), f) != EOF;
}

/* Write the object: the header, the three tables, the string table, then the contents
   of the sections that have them (all but bss). */
int obj_write(const char *path, const Object *o, char *err, unsigned long errlen) {
    StrTab tab = {NULL, 0, 0};
    unsigned long *sec_name = NULL, *sym_name = NULL, *sec_off = NULL;
    unsigned long i, pos, contents;
    FILE *f;
    int ok = 1;

    sec_name = malloc((o->nsections + 1) * sizeof *sec_name);
    sym_name = malloc((o->nsymbols + 1) * sizeof *sym_name);
    sec_off = malloc((o->nsections + 1) * sizeof *sec_off);
    for (i = 0; i < o->nsections; i++) {
        sec_name[i] = add_name(&tab, o->sections[i].name);
    }
    for (i = 0; i < o->nsymbols; i++) {
        sym_name[i] = add_name(&tab, o->symbols[i].name);
    }
    while (tab.len % 4) {
        tab.buf = obj_room(tab.buf, tab.len, &tab.cap, 1);
        tab.buf[tab.len++] = 0;
    }
    /* The contents follow the string table, one section after another. */
    contents = HEADER_BYTES + SECTION_BYTES * o->nsections + SYMBOL_BYTES * o->nsymbols +
               RELOC_BYTES * o->nrelocs + tab.len;
    for (i = 0; i < o->nsections; i++) {
        if (o->sections[i].kind == SEC_BSS) {
            sec_off[i] = 0;
        } else {
            sec_off[i] = contents;
            contents += o->sections[i].size;
        }
    }
    f = fopen(path, "wb");
    if (!f) {
        snprintf(err, errlen, "cannot write %s", path);
        return 1;
    }
    ok = OBJ_PUT_WORD(f, MAGIC) && OBJ_PUT_WORD(f, VERSION) &&
         OBJ_PUT_WORD(f, o->nsections) && OBJ_PUT_WORD(f, o->nsymbols) &&
         OBJ_PUT_WORD(f, o->nrelocs) && OBJ_PUT_WORD(f, tab.len) &&
         OBJ_PUT_WORD(f, 0) && OBJ_PUT_WORD(f, 0);
    for (i = 0; ok && i < o->nsections; i++) {
        const ObjSection *s = &o->sections[i];
        ok = OBJ_PUT_WORD(f, sec_name[i]) && OBJ_PUT_WORD(f, (unsigned long)s->kind) &&
             OBJ_PUT_WORD(f, s->size) && OBJ_PUT_WORD(f, sec_off[i]);
    }
    for (i = 0; ok && i < o->nsymbols; i++) {
        const ObjSymbol *s = &o->symbols[i];
        ok = OBJ_PUT_WORD(f, sym_name[i]) && OBJ_PUT_WORD(f, s->section) &&
             OBJ_PUT_WORD(f, s->value) && OBJ_PUT_WORD(f, (unsigned long)(s->global != 0));
    }
    for (i = 0; ok && i < o->nrelocs; i++) {
        const ObjReloc *r = &o->relocs[i];
        ok = OBJ_PUT_WORD(f, r->section) && OBJ_PUT_WORD(f, r->offset) &&
             OBJ_PUT_WORD(f, (unsigned long)r->kind) && OBJ_PUT_WORD(f, r->symbol) &&
             OBJ_PUT_WORD(f, (unsigned long)r->addend & 0xFFFFFFFFUL);
    }
    pos = tab.len;
    if (ok && pos) {
        ok = fwrite(tab.buf, 1, pos, f) == pos;
    }
    for (i = 0; ok && i < o->nsections; i++) {
        const ObjSection *s = &o->sections[i];
        unsigned long k;
        if (s->kind == SEC_BSS) {
            continue;
        }
        for (k = 0; ok && k < s->size / 4; k++) {
            ok = OBJ_PUT_WORD(f, s->words[k]);
        }
    }
    if (fclose(f) != 0) {
        ok = 0;
    }
    if (!ok) {
        snprintf(err, errlen, "cannot write %s", path);
    }
    free(tab.buf);
    free(sec_name);
    free(sym_name);
    free(sec_off);
    return !ok;
}

/* The word at byte offset off of the file's bytes. */
static unsigned long rd(const unsigned char *b, unsigned long off) {
    return (unsigned long)b[off] | ((unsigned long)b[off + 1] << 8) |
           ((unsigned long)b[off + 2] << 16) | ((unsigned long)b[off + 3] << 24);
}

/* The whole file, in memory; *len is its length. NULL when it cannot be read. */
unsigned char *obj_read_bytes(const char *path, unsigned long *len) {
    FILE *f = fopen(path, "rb");
    unsigned long cap = 65536, n = 0;
    unsigned char *buf;
    size_t got;
    if (!f) {
        return NULL;
    }
    buf = malloc(cap);
    while (buf && (got = fread(buf + n, 1, cap - n, f)) > 0) {
        unsigned char *nb;
        n += got;
        if (n == cap) {
            nb = realloc(buf, 2 * cap);
            if (!nb) {
                free(buf);
                buf = NULL;
                break;
            }
            buf = nb;
            cap *= 2;
        }
    }
    fclose(f);
    *len = n;
    return buf;
}

/* A name in the string table: its offset must be inside, and it must end inside. */
static int name_ok(const Object *o, unsigned long off, unsigned long tablen) {
    return off < tablen && memchr(o->strings + off, 0, tablen - off) != NULL;
}

/* Parse an object from its bytes. The arrays are allocated when the header says how big they are,
   so a failure can release what was read. Returns 0, or 1 with a message in err. */
int obj_parse(const unsigned char *buf, unsigned long n, const char *path, int member, Object *o,
              char *err, unsigned long errlen) {
    unsigned long ns, nsym, nrel, tablen, i, sec_base, sym_base, rel_base, tab_base;
    memset(o, 0, sizeof *o);
    if (n < HEADER_BYTES || rd(buf, 0) != MAGIC) {
        if (member) {
            snprintf(err, errlen, "%s is damaged: it is not an object", path);
        } else {
            snprintf(err, errlen, "%s is not an object or archive", path);
        }
        return 1;
    }
    if (rd(buf, 4) != VERSION) {
        snprintf(err, errlen, "%s is an object file of version %lu, not 1", path, rd(buf, 4));
        return 1;
    }
    ns = rd(buf, 8);
    nsym = rd(buf, 12);
    nrel = rd(buf, 16);
    tablen = rd(buf, 20);
    sec_base = HEADER_BYTES;
    sym_base = sec_base + SECTION_BYTES * ns;
    rel_base = sym_base + SYMBOL_BYTES * nsym;
    tab_base = rel_base + RELOC_BYTES * nrel;
    if (ns > n || nsym > n || nrel > n || tablen > n || tab_base > n || tab_base + tablen > n ||
        tablen % 4) {
        snprintf(err, errlen, member ? "%s is damaged: it is cut short" : "%s is cut short", path);
        return 1;
    }
    o->sections = calloc(ns + 1, sizeof *o->sections);
    o->symbols = calloc(nsym + 1, sizeof *o->symbols);
    o->relocs = calloc(nrel + 1, sizeof *o->relocs);
    o->strings = malloc(tablen + 1);
    o->nsections = ns;
    o->nsymbols = nsym;
    o->nrelocs = nrel;
    o->cap_sections = ns + 1;
    o->cap_symbols = nsym + 1;
    o->cap_relocs = nrel + 1;
    memcpy(o->strings, buf + tab_base, tablen);
    o->strings[tablen] = 0;
    for (i = 0; i < ns; i++) {
        unsigned long at = sec_base + SECTION_BYTES * i, size, contents;
        ObjSection *s = &o->sections[i];
        if (!name_ok(o, rd(buf, at), tablen)) {
            snprintf(err, errlen, "%s: a section name is outside the string table", path);
            goto fail;
        }
        s->name = o->strings + rd(buf, at);
        s->kind = (int)rd(buf, at + 4);
        size = rd(buf, at + 8);
        contents = rd(buf, at + 12);
        if (s->kind < SEC_TEXT || s->kind > SEC_BSS || size % 4 || (s->kind != SEC_BSS && size > n)) {
            snprintf(err, errlen, "%s: section %lu has a bad kind or size", path, i);
            goto fail;
        }
        s->size = size;
        if (s->kind != SEC_BSS) {
            unsigned long k;
            if (contents > n || size > n - contents) {
                snprintf(err, errlen, "%s: section %lu is cut short", path, i);
                goto fail;
            }
            s->words = calloc(size / 4 + 1, sizeof *s->words);
            for (k = 0; k < size / 4; k++) {
                s->words[k] = rd(buf, contents + 4 * k);
            }
        }
    }
    for (i = 0; i < nsym; i++) {
        unsigned long at = sym_base + SYMBOL_BYTES * i;
        ObjSymbol *s = &o->symbols[i];
        if (!name_ok(o, rd(buf, at), tablen)) {
            snprintf(err, errlen, "%s: a symbol name is outside the string table", path);
            goto fail;
        }
        s->name = o->strings + rd(buf, at);
        s->section = rd(buf, at + 4);
        s->value = rd(buf, at + 8);
        s->global = (rd(buf, at + 12) & 1) != 0;
        if (s->section != OBJ_UNDEF &&
            (s->section >= ns || s->value > o->sections[s->section].size)) {
            snprintf(err, errlen, "%s: symbol %s is outside its section", path, s->name);
            goto fail;
        }
    }
    for (i = 0; i < nrel; i++) {
        unsigned long at = rel_base + RELOC_BYTES * i, w;
        ObjReloc *r = &o->relocs[i];
        r->section = rd(buf, at);
        r->offset = rd(buf, at + 4);
        r->kind = (int)rd(buf, at + 8);
        r->symbol = rd(buf, at + 12);
        w = rd(buf, at + 16);
        r->addend = w >= 0x80000000UL ? (long long)w - 0x100000000LL : (long long)w;
        if (r->section >= ns || r->symbol >= nsym || r->kind < RELOC_ABS32 ||
            r->kind > RELOC_ABS16 || r->offset % 4 || r->offset + 4 > o->sections[r->section].size) {
            snprintf(err, errlen, "%s: relocation %lu is not valid", path, i);
            goto fail;
        }
    }
    return 0;
fail:
    obj_release(o);
    return 1;
}

/* Read the object from a file. Returns 0, or 1 with a message in err. */
int obj_read(const char *path, Object *o, char *err, unsigned long errlen) {
    unsigned long n;
    int failed;
    unsigned char *buf = obj_read_bytes(path, &n);
    if (!buf) {
        snprintf(err, errlen, "cannot read %s", path);
        return 1;
    }
    failed = obj_parse(buf, n, path, 0, o, err, errlen);
    free(buf);
    return failed;
}

/* Free what the object owns. */
void obj_release(Object *o) {
    unsigned long i;
    for (i = 0; i < o->nsections; i++) {
        free(o->sections[i].words);
    }
    free(o->sections);
    free(o->symbols);
    free(o->relocs);
    free(o->strings);
    memset(o, 0, sizeof *o);
}

/* The size of an archive member header, in bytes. */
#define AR_HEADER 60

/* A copy of a string, malloc'd. */
static char *copy_text(const char *s) {
    unsigned long len = strlen(s);
    char *c = malloc(len + 1);
    memcpy(c, s, len + 1);
    return c;
}

/* The header of the archive member at off: its name (16 bytes without trailing spaces, into
   name, which holds 17) and its size. Returns 0, or 1 when the header is not one. */
static int ar_header(const unsigned char *buf, unsigned long n, unsigned long off, char *name,
                     unsigned long *size) {
    unsigned long i, len = 16, v = 0;
    if (n - off < AR_HEADER || buf[off + 58] != '`' || buf[off + 59] != '\n') {
        return 1;
    }
    memcpy(name, buf + off, 16);
    while (len > 0 && name[len - 1] == ' ') {
        len--;
    }
    name[len] = 0;
    for (i = 48; i < 58; i++) {
        unsigned char c = buf[off + i];
        if (c == ' ') {
            continue;
        }
        if (c < '0' || c > '9') {
            return 1;
        }
        v = v * 10 + (c - '0');
    }
    *size = v;
    return 0;
}

/* The big-endian 32-bit number at p. */
static unsigned long be32(const unsigned char *p) {
    return ((unsigned long)p[0] << 24) | ((unsigned long)p[1] << 16) | ((unsigned long)p[2] << 8) |
           (unsigned long)p[3];
}

/* The symbol index (the member "/", size bytes at p in a file of n bytes): a count, then the offset
   of a member header per name. It is well formed when the count fits and every offset is inside
   the file. */
static int index_ok(const unsigned char *p, unsigned long size, unsigned long n) {
    unsigned long count, i;
    if (size < 4) {
        return 0;
    }
    count = be32(p);
    if (count > (size - 4) / 4) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        unsigned long off = be32(p + 4 + 4 * i);
        if (off >= n || n - off < AR_HEADER) {
            return 0;
        }
    }
    return 1;
}

/* Read the members of an archive from its bytes, in order. The symbol index (the member named
   "/") is checked and skipped. Returns 0, or 1 with a message in err (then nothing is left
   allocated). */
static int read_archive(const char *path, const unsigned char *buf, unsigned long n,
                        Member **out, unsigned long *count, char *err, unsigned long errlen) {
    unsigned long pos = AR_MAGIC_BYTES, cap = 0, k = 0;
    Member *ms = NULL;
    while (pos < n) {
        char raw[17];
        unsigned long size, len;
        if (ar_header(buf, n, pos, raw, &size) || size > n - pos - AR_HEADER) {
            snprintf(err, errlen, "%s: a member header is bad or cut short", path);
            goto fail;
        }
        if (strcmp(raw, "/") == 0) {
            if (!index_ok(buf + pos + AR_HEADER, size, n)) {
                snprintf(err, errlen, "%s: the symbol index is damaged", path);
                goto fail;
            }
        } else {
            Member *m;
            ms = obj_room(ms, k, &cap, sizeof *ms);
            m = &ms[k];
            len = strlen(raw);
            if (len > 0 && raw[len - 1] == '/') {
                raw[len - 1] = 0;
            }
            m->name = copy_text(raw);
            m->path = malloc(strlen(path) + strlen(raw) + 3);
            sprintf(m->path, "%s(%s)", path, raw);
            m->group = 0;
            if (obj_parse(buf + pos + AR_HEADER, size, m->path, 1, &m->obj, err, errlen)) {
                free(m->name);
                free(m->path);
                goto fail;
            }
            k++;
        }
        pos += AR_HEADER + size + (size & 1);
    }
    *out = ms;
    *count = k;
    return 0;
fail:
    members_release(ms, k);
    return 1;
}

/* Free the members: their names and what their objects own. */
void members_release(Member *m, unsigned long count) {
    unsigned long i;
    for (i = 0; i < count; i++) {
        free(m[i].name);
        free(m[i].path);
        obj_release(&m[i].obj);
    }
    free(m);
}

/* Read a file that is an object or an archive (see obj.h). */
int obj_read_file(const char *path, int *is_archive, Member **members, unsigned long *count,
                  char *err, unsigned long errlen) {
    unsigned long n;
    unsigned char *buf = obj_read_bytes(path, &n);
    Member *m;
    *members = NULL;
    *count = 0;
    *is_archive = 0;
    if (!buf) {
        snprintf(err, errlen, "cannot read %s", path);
        return 1;
    }
    if (n >= AR_MAGIC_BYTES && memcmp(buf, AR_MAGIC, AR_MAGIC_BYTES) == 0) {
        int failed;
        *is_archive = 1;
        failed = read_archive(path, buf, n, members, count, err, errlen);
        free(buf);
        return failed;
    }
    m = calloc(1, sizeof *m);
    if (obj_parse(buf, n, path, 0, &m->obj, err, errlen)) {
        free(buf);
        free(m);
        return 1;
    }
    free(buf);
    m->name = copy_text(path);
    m->path = copy_text(path);
    *members = m;
    *count = 1;
    return 0;
}
