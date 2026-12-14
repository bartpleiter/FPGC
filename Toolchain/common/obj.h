/* The object file (B32O, version 1): b32as writes it with -c, b32ar puts it in archives and
   b32ld links it. The file is little-endian 32-bit words, in this order:

     header       "B32O", the version, the counts of sections, symbols and relocations,
                  the bytes of the strings, and two zero words
     sections     name, kind, size in bytes, where the contents are in the file (0 for bss)
     symbols      name, section (OBJ_UNDEF when undefined), value, 1 when global
     relocations  section, offset, kind, symbol, addend
     strings      the names, each ending in a NUL, padded to a whole word
     contents     the words of each section but bss

   A name is where it starts in the strings. */
#ifndef B32_OBJ_H
#define B32_OBJ_H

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

/* The largest image: the 64 MiB of SDRAM. The base address doesn't count, as the image of the
   boot ROM is at 0x04000000. */
#define IMAGE_LIMIT 0x04000000UL

/* The section of an undefined symbol. */
#define OBJ_UNDEF 0xFFFFFFFFUL

/* start is the address in the image, when b32as makes an image. */
typedef struct {
    const char *name;
    int kind;
    unsigned long size;
    unsigned long *words;
    unsigned long start;
} ObjSection;

typedef struct {
    const char *name;
    unsigned long section;
    unsigned long value;
    int global;
} ObjSymbol;

/* The word at offset in section gets the address of symbol plus addend, in the field of kind. */
typedef struct {
    unsigned long section;
    unsigned long offset;
    int kind;
    unsigned long symbol;
    long long addend;
} ObjReloc;

typedef struct {
    ObjSection *sections;
    unsigned long nsections, cap_sections;
    ObjSymbol *symbols;
    unsigned long nsymbols, cap_symbols;
    ObjReloc *relocs;
    unsigned long nrelocs, cap_relocs;
} Object;

/* Write one word, little-endian. A tool checks for write errors when it closes the file. */
void put_word(FILE *f, unsigned long w);

void obj_write(const char *path, const Object *o);

/* Read an object from the n bytes of a file. name is the file in the messages. */
void obj_parse(const char *bytes, unsigned long n, const char *name, Object *o);

#endif
