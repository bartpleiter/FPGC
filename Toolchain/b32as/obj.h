/* B32O: the object file, version 1. b32as writes it (-c) and
   b32ld reads it. The reader and the writer are here once, for both programs.

   The memory is malloc'd: the linker is built from the ld/ sources and this file, without util.c.
   obj_release frees what the object owns; the names belong to whoever made them (the
   reader keeps them in `strings`; the assembler points them at its own symbols). */
#ifndef B32AS_OBJ_H
#define B32AS_OBJ_H

#include <stdio.h>

/* Section kinds, in the order of the image. */
enum { SEC_TEXT, SEC_RODATA, SEC_DATA, SEC_BSS };

/* Relocation kinds. */
enum {
    RELOC_ABS32 = 1,
    RELOC_LO16,
    RELOC_HI16,
    RELOC_BRANCH16,
    RELOC_JUMP27,
    RELOC_SAVPC16,
    RELOC_ABS16
};

/* The largest image: the SDRAM of the machine, 64 MiB. A bigger one cannot be
   loaded, so b32as and b32ld refuse it before its words are allocated. The place (--base) does
   not count: the flash is at 0x04000000. */
#define IMAGE_LIMIT 0x04000000UL

/* The section index of an undefined symbol in the file. */
#define OBJ_UNDEF 0xFFFFFFFFUL

/* One section: its name, kind and size in bytes, and its words (size / 4 of them).
   `start` is the address in the image, when the assembler lays out an image itself. */
typedef struct {
    const char *name;
    int kind;
    unsigned long size;
    unsigned long *words;
    unsigned long start;
} ObjSection;

/* One symbol: a label of the file (local or global), or an external name (undefined). */
typedef struct {
    const char *name;
    unsigned long section;   /* index in the sections, or OBJ_UNDEF */
    unsigned long value;     /* byte offset in its section */
    int global;
} ObjSymbol;

/* One relocation: the word at `offset` in `section` gets the value of `symbol` + addend. */
typedef struct {
    unsigned long section;
    unsigned long offset;
    int kind;
    unsigned long symbol;
    long long addend;
} ObjReloc;

/* A whole object. The capacities are for obj_room. */
typedef struct {
    ObjSection *sections;
    unsigned long nsections, cap_sections;
    ObjSymbol *symbols;
    unsigned long nsymbols, cap_symbols;
    ObjReloc *relocs;
    unsigned long nrelocs, cap_relocs;
    char *strings;          /* the names the reader read (NULL when none) */
} Object;

/* Room for one more item at index count of an array of `size`-byte items with capacity
   *cap. Returns the array, which may have moved. Exits when memory runs out. */
void *obj_room(void *items, unsigned long count, unsigned long *cap, unsigned long size);

/* Write one word, little-endian. Returns 1 on success. */
int obj_put_word(FILE *f, unsigned long w);
/* The same as obj_put_word, as a macro: the section words are written in a loop (w is
   evaluated four times, so it must be a plain expression). */
#define OBJ_PUT_WORD(f, w)                                                           \
    (fputc((int)((w) & 0xFF), (f)) != EOF && fputc((int)(((w) >> 8) & 0xFF), (f)) != EOF && \
     fputc((int)(((w) >> 16) & 0xFF), (f)) != EOF && fputc((int)(((w) >> 24) & 0xFF), (f)) != EOF)

/* Write the object to a file. Returns 0, or 1 with a message in err. */
int obj_write(const char *path, const Object *o, char *err, unsigned long errlen);

/* Read an object from a file. Returns 0, or 1 with a message in err (o is then released). */
int obj_read(const char *path, Object *o, char *err, unsigned long errlen);

/* Free what the object owns (its arrays, the words of its sections and its strings). */
void obj_release(Object *o);

/* Parse an object from its bytes (n of them). member is 1 for an archive member, whose damage is
   reported as the member's. Returns 0, or 1 with a message in err. */
int obj_parse(const unsigned char *buf, unsigned long n, const char *path, int member, Object *o,
              char *err, unsigned long errlen);

/* The whole contents of a file (malloc'd, with its length in *len). NULL when it cannot be read. */
unsigned char *obj_read_bytes(const char *path, unsigned long *len);

/* One object of the linker's input: from an object file (group 0) or a member of an archive
   (group: the number of the archive, 1 for the first, the same for all its members). name is
   the member's own name, path what the messages show ("lib.a(g.o)" for a member). Both are
   malloc'd. */
typedef struct {
    char *name;
    char *path;
    unsigned long group;
    Object obj;
} Member;

/* Read a file that is an object or an archive. An object
   gives one member; an archive gives its members in order, not its index. *is_archive says
   which. Returns 0 and the members (*members, *count, to be freed with members_release), or 1
   with a message in err. The group of the members is left at 0. */
int obj_read_file(const char *path, int *is_archive, Member **members, unsigned long *count,
                  char *err, unsigned long errlen);

/* Free the members (their names, and what their objects own). */
void members_release(Member *m, unsigned long count);

/* The magic of an archive: "!<arch>" and a newline. */
#define AR_MAGIC "!<arch>\n"
#define AR_MAGIC_BYTES 8

#endif
