/* b32as: the types and the functions shared by the stages.

   lexer.c   reading text: lines, comments, tokens, operands (not placed yet)
   place.c   pass 1: each line becomes statements in its section, labels and constants get
             their offsets
   encode.c  pass 2: each statement becomes its 32-bit word, once the labels are known (or a
             relocation, for an object file)
   obj.c     the object file (B32O), read and written
   symtab.c  the labels and constants, by name
   util.c    memory (all of it is released at the end) and errors
   main.c    the command line and the files

   Behaviour follows FPGC's b32asm (assembler.py, isa.py) byte for byte, for a file without
   the object directives (.global, the sections, .zero); with them, the image is that of
   the linker. */
#ifndef B32AS_ASM_H
#define B32AS_ASM_H

#include "obj.h"

/* Operand kinds, and the masks K_* that say which kinds a check accepts. */
enum { OP_REG, OP_INT, OP_LABEL };
enum { K_REG = 1, K_INT = 2, K_LABEL = 4 };

/* The part of a label that an operand uses: its address, or one 16-bit half. */
enum { PART_ADDR, PART_LOW, PART_HIGH };

/* Symbol kinds. */
enum { SYM_LABEL, SYM_CONST };

/* The section index of a symbol that is not defined in the file. */
#define SYM_NO_SECTION (-1)

/* An operand. Numbers are saturated at 2^40 in magnitude: every range check
   rejects them anyway, and an unused huge constant is accepted, as in Python. */
typedef struct {
    int kind;
    int reg;            /* OP_REG: 0 to 15 */
    long long value;    /* OP_INT */
    const char *name;   /* OP_LABEL */
    int part;           /* OP_LABEL: PART_ADDR, PART_LOW or PART_HIGH */
    long long addend;   /* OP_LABEL: NAME+N or NAME-N, N in bytes (0 when there is none) */
    struct Sym *sym;    /* OP_LABEL: the symbol found when the operand was read, or NULL */
} Operand;

/* One statement, before it is encoded: one word, or N zero words for .zero N.
   Pseudo-instructions are expanded. */
typedef struct {
    const char *mnem;   /* a mnemonic, or ".dw" for a data word, or ".zero" */
    int nops;
    const Operand *ops; /* its operands (the caller's, valid during emit_stmt) */
    int line;           /* the source line, for error messages */
    int sec;            /* the section it is in (an index in the object's sections) */
    unsigned long off;  /* its byte offset in that section */
} Stmt;

/* The object being assembled, and the section that new statements go to (-1 before the
   first one). pass is 1 while the source is placed (sizes, labels, constants) and 2 while
   it is encoded: the statements are not kept, the source is read again. */
typedef struct {
    Object obj;
    int cur;
    int pass;
    unsigned long bytes; /* the bytes of all sections so far (pass 1 bounds them by IMAGE_LIMIT) */
} Unit;

/* The source, read a line at a time: its breaks are those of Python's splitlines(). The
   bytes come from buf (refilled in blocks; a break longer than one byte is looked at
   before it is taken). The line is text (NUL-terminated, changed in place by the lexer), valid until the
   next read_line. */
typedef struct {
    FILE *f;
    unsigned char buf[4097];   /* the byte at len is always 0 (the scan stops there) */
    unsigned long pos, len;
    int eof;
    char *text;
    unsigned long cap;
} Source;

/* The tokens of an operand list. */
typedef struct {
    char **items;
    int count;
    int cap;
} Tokens;

/* A symbol: a label (its value is the offset in its section, and `index` its number in the
   object's symbol table) or a constant (.equ, its value, and no index). */
typedef struct Sym {
    const char *name;
    int kind;
    long long value;
    int section;        /* the section of a label, or SYM_NO_SECTION */
    int global;
    int index;          /* labels: the symbol number in the object; constants: -1 */
    int def_line;       /* constants: the line of the .equ (a name used before it is a label) */
    unsigned long hash; /* the hash of the name, compared before the name */
    struct Sym *next;
} Sym;

/* Check that an instruction has `count` operands of the kinds in `want` (K_* masks).
   The CHECK macro gives the masks in place: CHECK(line, m, ops, n, K_REG, K_INT). */
#define CHECK(line, mnem, ops, nops, ...)                                     \
    do {                                                                      \
        static const int want_[] = {__VA_ARGS__};                             \
        const int n_ = (int)(sizeof want_ / sizeof want_[0]);                 \
        int i_, ok_ = (nops) == n_;                                           \
        for (i_ = 0; ok_ && i_ < n_; i_++) { /* the kinds, inline: the usual case */ \
            int bit_ = (ops)[i_].kind == OP_REG ? K_REG :                     \
                       (ops)[i_].kind == OP_INT ? K_INT : K_LABEL;            \
            ok_ = (want_[i_] & bit_) != 0;                                    \
        }                                                                     \
        if (!ok_) {                                                           \
            check_operands((line), (mnem), (ops), (nops), want_, n_);         \
        }                                                                     \
    } while (0)

/* util.c */
extern const char *source_name;
void fail(int line, const char *msg);
void *xmalloc(unsigned long size);
void *xrealloc(void *old, unsigned long size);
void xfree(void *p);
void release_all(void);
void *perm_alloc(unsigned long size);
char *perm_strndup(const char *s, unsigned long len);
int streq(const char *a, const char *b);

/* A string equal to a literal: the first two bytes are tested before the call (most differ
   there; a nonempty string with the same first byte has a second byte to compare). */
#define SAME(a, b) ((a)[0] == (b)[0] && (a)[1] == (b)[1] && streq((a), (b)))

/* symtab.c */
Sym *sym_find(const char *name);
Sym *sym_add(const char *name, int kind, long long value);
int sym_label_count(void);
Sym *sym_label(int index);

/* lexer.c */
/* The ASCII characters that Python's str.isspace() takes (a macro: it is used per byte). */
#define is_space(c) (byte_class[(unsigned char)(c)] & 8)
extern unsigned char byte_class[256];
int is_name(const char *s);
int reg_number(const char *s);
int is_reg_like(const char *s);
int parse_number(const char *s, long long *out);
unsigned long unquote(const char *t, unsigned long len, char quote, char *out, int line);
int source_open(Source *s, const char *path);
void source_close(Source *s);
char *read_line(Source *s, unsigned long *len);
char *trim(char *s, long n, unsigned long *len);
/* The next token of an operand list from the position q (as next_token takes it), in tok (NULL at
   the end). A macro: the operand reader's loop calls it once per token. */
#define NEXT_TOKEN(q, tok)                                                              \
    do {                                                                                \
        int in_char_ = 0, escaped_ = 0;                                                 \
        unsigned char c_;                                                               \
        while (byte_class[(unsigned char)*(q)] & 8) {                                   \
            (q)++;                                                                      \
        }                                                                               \
        if (!*(q)) {                                                                    \
            (tok) = NULL;                                                               \
        } else {                                                                        \
            (tok) = (q);                                                                \
            for (;;) {                                                                  \
                if (!escaped_) {                                                        \
                    while (!(byte_class[(unsigned char)*(q)] & 4)) {                    \
                        (q)++;                                                          \
                    }                                                                   \
                }                                                                       \
                c_ = (unsigned char)*(q);                                               \
                if (c_ == 0) {                                                          \
                    break;                                                              \
                }                                                                       \
                if ((byte_class[c_] & 8) && !in_char_) {                                \
                    break;                                                              \
                }                                                                       \
                if (escaped_) {                                                         \
                    escaped_ = 0;                                                       \
                } else if (c_ == '\\' && in_char_) {                                    \
                    escaped_ = 1;                                                       \
                } else if (c_ == '\'') {                                                \
                    in_char_ = !in_char_;                                               \
                }                                                                       \
                (q)++;                                                                  \
            }                                                                           \
            if (*(q)) {                                                                 \
                *(q)++ = 0;                                                             \
            }                                                                           \
        }                                                                               \
    } while (0)

Tokens split_tokens(char *text);
void parse_operand(const char *tok, int line, Operand *o);
Operand op_reg(int reg);
Operand op_int(long long value);
Operand op_label(const char *name, int part);

/* place.c: the source is read in pass 1 (sizes, labels, constants) and again in pass 2
   (the words), from the file at path. */
void place(const char *path, Unit *u, int pass);

/* encode.c. encode_begin after pass 1: the sections are laid out (Object: at 0, the labels
   stay offsets; otherwise in the image at base, in the order text, rodata, data, bss) and
   get their words. emit_stmt for each statement of pass 2, then encode_end. */
void check_operands(int line, const char *mnem, const Operand *ops, int nops,
                    const int *want, int count);
void encode_begin(Unit *u, int object, long long base);
void emit_stmt(Unit *u, Stmt *st);
void encode_end(Unit *u, int object);

#endif
