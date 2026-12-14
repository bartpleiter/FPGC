/* Writing and reading the object file. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "obj.h"
#include "util.h"

#define MAGIC 0x4F323342UL /* "B32O" */
#define VERSION 1
#define HEADER_WORDS 8
#define SECTION_WORDS 4
#define SYMBOL_WORDS 4
#define RELOC_WORDS 5

void put_word(FILE *f, unsigned long w) {
    fputc((int)(w & 0xFF), f);
    fputc((int)((w >> 8) & 0xFF), f);
    fputc((int)((w >> 16) & 0xFF), f);
    fputc((int)((w >> 24) & 0xFF), f);
}

/* The strings take the section names, then the symbol names, in order. */
void obj_write(const char *path, const Object *o) {
    FILE *f = fopen(path, "wb");
    unsigned long i, k, strings = 0, name = 0, contents;
    if (!f) {
        die("cannot write %s", path);
    }
    for (i = 0; i < o->nsections; i++) {
        strings += strlen(o->sections[i].name) + 1;
    }
    for (i = 0; i < o->nsymbols; i++) {
        strings += strlen(o->symbols[i].name) + 1;
    }
    strings = (strings + 3) / 4 * 4;
    contents = 4 * (HEADER_WORDS + SECTION_WORDS * o->nsections + SYMBOL_WORDS * o->nsymbols +
                    RELOC_WORDS * o->nrelocs) + strings;

    put_word(f, MAGIC);
    put_word(f, VERSION);
    put_word(f, o->nsections);
    put_word(f, o->nsymbols);
    put_word(f, o->nrelocs);
    put_word(f, strings);
    put_word(f, 0);
    put_word(f, 0);
    for (i = 0; i < o->nsections; i++) {
        const ObjSection *s = &o->sections[i];
        put_word(f, name);
        put_word(f, (unsigned long)s->kind);
        put_word(f, s->size);
        put_word(f, s->kind == SEC_BSS ? 0 : contents);
        name += strlen(s->name) + 1;
        if (s->kind != SEC_BSS) {
            contents += s->size;
        }
    }
    for (i = 0; i < o->nsymbols; i++) {
        const ObjSymbol *s = &o->symbols[i];
        put_word(f, name);
        put_word(f, s->section);
        put_word(f, s->value);
        put_word(f, (unsigned long)s->global);
        name += strlen(s->name) + 1;
    }
    for (i = 0; i < o->nrelocs; i++) {
        const ObjReloc *r = &o->relocs[i];
        put_word(f, r->section);
        put_word(f, r->offset);
        put_word(f, (unsigned long)r->kind);
        put_word(f, r->symbol);
        put_word(f, (unsigned long)r->addend & 0xFFFFFFFFUL);
    }
    for (i = 0; i < o->nsections; i++) {
        fwrite(o->sections[i].name, 1, strlen(o->sections[i].name) + 1, f);
    }
    for (i = 0; i < o->nsymbols; i++) {
        fwrite(o->symbols[i].name, 1, strlen(o->symbols[i].name) + 1, f);
    }
    for (; name < strings; name++) {
        fputc(0, f);
    }
    for (i = 0; i < o->nsections; i++) {
        if (o->sections[i].kind != SEC_BSS) {
            for (k = 0; k < o->sections[i].size / 4; k++) {
                put_word(f, o->sections[i].words[k]);
            }
        }
    }
    if (ferror(f) | fclose(f)) {
        die("cannot write %s", path);
    }
}

/* The word at byte offset at. */
static unsigned long word_at(const unsigned char *b, unsigned long at) {
    return b[at] | (unsigned long)b[at + 1] << 8 | (unsigned long)b[at + 2] << 16 |
           (unsigned long)b[at + 3] << 24;
}

/* A file whose counts or offsets point outside it would make the reader read past its end. */
static void check(int ok, const char *name) {
    if (!ok) {
        die("%s is damaged", name);
    }
}

/* The name at offset at of the strings, which must end inside them. */
static const char *name_at(const char *strings, unsigned long size, unsigned long at,
                           const char *name) {
    check(at < size && memchr(strings + at, 0, size - at) != NULL, name);
    return strings + at;
}

void obj_parse(const char *bytes, unsigned long n, const char *name, Object *o) {
    const unsigned char *b = (const unsigned char *)bytes;
    unsigned long i, k, at, size;
    const char *strings;

    if (n < 4 * HEADER_WORDS || word_at(b, 0) != MAGIC) {
        die("%s is not an object file", name);
    }
    if (word_at(b, 4) != VERSION) {
        die("%s is an object file of version %lu, not %d", name, word_at(b, 4), VERSION);
    }
    memset(o, 0, sizeof *o);
    o->nsections = word_at(b, 8);
    o->nsymbols = word_at(b, 12);
    o->nrelocs = word_at(b, 16);
    size = word_at(b, 20);
    check(o->nsections < n && o->nsymbols < n && o->nrelocs < n && size <= n && size % 4 == 0,
          name);
    at = 4 * (HEADER_WORDS + SECTION_WORDS * o->nsections + SYMBOL_WORDS * o->nsymbols +
              RELOC_WORDS * o->nrelocs);
    check(at <= n && size <= n - at, name);
    strings = bytes + at;
    o->sections = xmalloc(o->nsections * sizeof *o->sections);
    o->symbols = xmalloc(o->nsymbols * sizeof *o->symbols);
    o->relocs = xmalloc(o->nrelocs * sizeof *o->relocs);
    o->cap_sections = o->nsections;
    o->cap_symbols = o->nsymbols;
    o->cap_relocs = o->nrelocs;

    at = 4 * HEADER_WORDS;
    for (i = 0; i < o->nsections; i++, at += 4 * SECTION_WORDS) {
        ObjSection *s = &o->sections[i];
        unsigned long contents = word_at(b, at + 12);
        s->name = name_at(strings, size, word_at(b, at), name);
        s->kind = (int)word_at(b, at + 4);
        s->size = word_at(b, at + 8);
        s->words = NULL;
        s->start = 0;
        check(s->kind >= SEC_TEXT && s->kind <= SEC_BSS && s->size % 4 == 0, name);
        if (s->kind != SEC_BSS) {
            check(contents <= n && s->size <= n - contents, name);
            s->words = xmalloc(s->size / 4 * sizeof *s->words);
            for (k = 0; k < s->size / 4; k++) {
                s->words[k] = word_at(b, contents + 4 * k);
            }
        }
    }
    for (i = 0; i < o->nsymbols; i++, at += 4 * SYMBOL_WORDS) {
        ObjSymbol *s = &o->symbols[i];
        s->name = name_at(strings, size, word_at(b, at), name);
        s->section = word_at(b, at + 4);
        s->value = word_at(b, at + 8);
        s->global = word_at(b, at + 12) & 1;
        check(s->section == OBJ_UNDEF ||
                  (s->section < o->nsections && s->value <= o->sections[s->section].size),
              name);
    }
    for (i = 0; i < o->nrelocs; i++, at += 4 * RELOC_WORDS) {
        ObjReloc *r = &o->relocs[i];
        unsigned long addend = word_at(b, at + 16);
        r->section = word_at(b, at);
        r->offset = word_at(b, at + 4);
        r->kind = (int)word_at(b, at + 8);
        r->symbol = word_at(b, at + 12);
        r->addend = addend >= 0x80000000UL ? (long long)addend - 0x100000000LL : (long long)addend;
        check(r->section < o->nsections && r->symbol < o->nsymbols && r->kind >= RELOC_ABS32 &&
                  r->kind <= RELOC_ABS16 && r->offset % 4 == 0 &&
                  r->offset + 4 <= o->sections[r->section].size,
              name);
    }
}
