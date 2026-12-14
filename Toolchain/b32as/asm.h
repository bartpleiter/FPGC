/* b32as, the assembler for B32P4. It works in two passes over the source:

   parse.c    pass 1: each line becomes statements of one word each, in their section,
              and the labels get their offsets
   encode.c   pass 2: each statement becomes its 32-bit word, now that all labels are known
   symbols.c  the labels and constants, by name
   main.c     the command line, reading the source and writing the output

   The output is an image of the sections laid out from a base address, or an object file
   for b32ld (obj.c). */
#ifndef B32AS_ASM_H
#define B32AS_ASM_H

#include <string.h>

#include "obj.h"

#define streq(a, b) (strcmp((a), (b)) == 0)

/* The kinds of operands. They are bits, so that a check can accept several. */
enum { REG = 1, NUM = 2, LABEL = 4 };

/* The part of a label's address that an operand uses. */
enum { WHOLE, LOW_HALF, HIGH_HALF };

typedef struct {
    int kind;
    int reg;
    long long value;
    const char *name;  /* of a label */
    long long addend;  /* in bytes, from NAME+N or NAME-N */
    int part;
} Operand;

/* One word of the output, or the words of a .zero, after the pseudo-instructions are
   expanded. */
typedef struct {
    const char *mnemonic;  /* an instruction, .dw or .zero */
    Operand ops[3];
    int nops;
    int line;
    int section;
    unsigned long offset;  /* in bytes, from the start of the section */
} Statement;

/* What pass 1 makes: the statements, and the sections in the object they go to. */
typedef struct {
    Object obj;
    Statement *statements;
    int count, cap;
    int section;          /* the current section, -1 before the first one */
    unsigned long bytes;  /* the size of all sections together */
    int object;           /* 1 for an object file (-c), 0 for an image */
} Program;

/* A label or a constant (.equ). A label's value is its offset in its section. */
typedef struct Symbol {
    const char *name;
    int is_constant;
    long long value;
    int section;  /* of a label, or -1 while it isn't defined in the file */
    int global;
    int index;    /* of a label, its number in the object's symbol table */
    struct Symbol *next;
} Symbol;

/* main.c */
extern const char *source_name;
void fail(int line, const char *format, ...);
void *xmalloc(unsigned long size);
void *xrealloc(void *p, unsigned long size);

/* symbols.c */
extern Symbol **labels;
extern int n_labels;
Symbol *find_symbol(const char *name);
Symbol *add_symbol(const char *name, int is_constant);

/* parse.c */
int parse_number(const char *s, long long *value);
void parse(char *text, Program *p);

/* encode.c */
void check(const Statement *st, int count, ...);
void encode(Program *p, long long base);

#endif
