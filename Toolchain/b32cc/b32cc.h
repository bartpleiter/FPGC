/* b32cc: the declarations shared between its files. */
#ifndef B32CC_H
#define B32CC_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct Token Token;
typedef struct Type Type;
typedef struct Node Node;
typedef struct Obj Obj;
typedef struct IrInst IrInst;
typedef struct Block Block;
typedef struct IrFunc IrFunc;
typedef struct IrGlobal IrGlobal;
typedef struct IrProgram IrProgram;
typedef struct Reloc Reloc;
typedef struct Initializer Initializer;

/* ------------------------------------------------------------ util.c */

/* Prints "FILE:LINE:COL: error: MESSAGE" to stderr and exits 1. */
void __attribute__((noreturn)) error_at(const Token *tok, const char *fmt, ...);
/* Prints "b32cc: error: MESSAGE" to stderr and exits 1 (no position). */
void __attribute__((noreturn)) fatal(const char *fmt, ...);

extern int nest_depth; /* parser nesting: parentheses, blocks, declarators, braces */
void nest_push(const Token *tok, const char *what); /* error_at and exit when over the limit */
void *xcalloc(size_t n, size_t size); /* zeroed; exits on failure */
void *xmalloc(size_t size); /* exits on failure */
char *xstrndup(const char *s, size_t n);
char *format(const char *fmt, ...); /* a new string, like sprintf */

/* --mem-stats, where the memory goes. One counting wrapper (util.c) behind
 * every allocation of the compiler: the malloc family below is routed through it
 * in every cc/ file, with a tag for the kind that allocated (mem_tag, set where
 * the pipeline changes phase). With --mem-stats it counts bytes allocated and
 * live per kind and the peak of the live bytes; mem_report prints them at exit.
 * Without the flag the wrappers pass through, so the normal run pays one branch. */
enum { MEM_OTHER, MEM_TOKENS, MEM_AST, MEM_IR, MEM_MIR, MEM_ASM, MEM_KINDS };
extern int mem_stats_on;
void mem_tag(int kind);          /* the kind allocations are tagged with now */
void *mem_malloc(size_t n);      /* exits on failure, like xmalloc */
void *mem_calloc(size_t n, size_t sz);
void *mem_realloc(void *p, size_t n);
void mem_free(void *p);          /* free(NULL) stays free(NULL) */
void mem_report(void);           /* --mem-stats: the counts to stderr */
void mem_dump(const char *when); /* --mem-stats: the live bytes per kind at a point */
unsigned long long mem_live_bytes(int kind); /* 64 bits, like the counters */
#define malloc(n) mem_malloc(n)
#define calloc(n, s) mem_calloc(n, s)
#define realloc(p, n) mem_realloc(p, n)
#define free(p) mem_free(p)

/* ------------------------------------------------------------ lex.c */

typedef enum {
    TK_IDENT,   /* a name */
    TK_KEYWORD, /* one of C99's 37 keywords */
    TK_NUM,     /* an integer constant */
    TK_CHAR,    /* a character constant */
    TK_STR,     /* a string literal */
    TK_PUNCT,   /* a punctuator */
    TK_EOF,
} TokenKind;

/* A set of macro names that must not expand a token (the hide sets). */
typedef struct HideSet {
    struct HideSet *next;
    char *name;
} HideSet;

struct Token {
    TokenKind kind;
    Token *next;
    const char *loc; /* the first byte, in the source text */
    int len;         /* the spelling's length in bytes */
    uint64_t val;    /* TK_NUM: the value of the digits; TK_CHAR: the value as int (signed char) */
    char *str;       /* TK_STR: the bytes, escapes done, with a 0 added */
    const char *digraph; /* a digraph token (a macro body's <: :> <% %> %:) keeps its
                            spelling: # stringizes what was written (6.10.3.2) */
    int str_len;     /* TK_STR: the number of bytes, without the added 0 */
    uint32_t *wstr;  /* TK_STR and wide: the long elements, with a 0 added */
    const char *file;
    int line, col; /* from 1; col counts bytes */
    HideSet *hideset; /* the macros that must not expand this token */
    /* the one-bit flags (and is_float's two bits) share one word: the struct
     * is the biggest allocation of a big file, and 32 bytes of it were padding. */
    unsigned too_big:1; /* TK_NUM: the digits do not fit uint64 */
    unsigned is_float:2; /* TK_NUM: 1 double, 2 its 'f' float; the double's
                            bits are in val above */
    unsigned wide:1; /* TK_CHAR/TK_STR: L-prefixed, the elements are long */
    unsigned at_bol:1; /* the first token of its line; also the first of the file */
    unsigned has_space:1; /* whitespace or a comment before it on the same line */
    unsigned splice:1; /* the ## came from a macro body; it pastes in the rescan */
    unsigned marker:1; /* an empty argument next to ## (a placemarker); dropped in the paste */
    unsigned from_macro:1; /* the token is part of a macro's expansion; a # is not a directive */
    unsigned in_rep:1; /* part of a consumed replacement list; the graves list frees it */
    unsigned keep_space:1; /* this token is the expansion's first, and an empty
                              argument in front of it was dropped: its own has_space
                              survives the call site's spacing (a (G() y)) */
    unsigned space_after:1; /* an empty parameter with a space in front of it was
                               the body's last: the space passes out of the expansion
                               to the token after it (T() in XS(T(), y) keeps "12 ,") */
    unsigned bad:1;    /* an unterminated string or character constant: the token is
                          emitted anyway and the preprocessor reports it only where the
                          token survives (a skipped group drops it, so don't is fine) */
    unsigned badnum:1; /* a pp-number that is not a valid constant (10abc, 1.5abc,
                          1u8); the error is at its use, so a paste (cat(0x,1F))
                          stays legal - reported like bad above */
    unsigned badesc:1; /* an invalid escape ("\q"): like bad, reported only where the
                          token survives (a skipped #if 0 group drops it, don't is fine) */
};

/* The tokens of src (a whole file), ending with a TK_EOF token. Errors end the program.
 * phase 2 first (backslash-newlines spliced); positions are the physical ones. */
Token *lex(const char *path, const char *src);
/* the spliced texts of this unit's lex() calls (the main file and every
 * #include); the tokens point into them, so they die with the tokens. */
void lex_text_free(void);
/* release a whole token list once the parse is done (string literals are copied). */
void free_tokens(Token *t);
Token *tok_alloc(void); /* token free list; see lex.c */
unsigned fnv_hash(const char *s, int n); /* FNV-1a, shared by the keyword and name hashes */
void free_tok_strings(Token *t); /* like free_tokens, plus str/wstr (not from_macro's) */
void free_tok1(Token *t); /* one token struct (+ its strings), does not follow next */
void tok_pool_drain(void); /* the pool's structs go back to the OS */
void tok_drop(Token *t); /* one struct to the pool, strings left alone (shared or taken) */
/* Whether tok is a keyword or punctuator spelled s. */
int tok_is(const Token *tok, const char *s);

/* ------------------------------------------------------------ pp.c */

/* The -I DIRs and the -D NAME[=VALUE]s of the command line, set before the first preprocess. */
void pp_set_options(char **dirs, int ndirs, char **defines, int ndefines);

/* The tokens of a file after preprocessing (directives done, macros expanded). */
Token *preprocess(Token *tok);

/* a new translation unit: the file's own macros and #line state. */
void pp_reset(void);

/* The kinds of type. */
typedef enum {
    TY_VOID, TY_BOOL, TY_CHAR, TY_SHORT, TY_INT, TY_LONG, TY_LLONG, TY_FLOAT, TY_DOUBLE,
    TY_LDOUBLE, /* a float lives in a register as a double; long double is double's
                 * size, alignment and format (C99 6.2.5p10), but its own kind */
    TY_PTR, TY_ARRAY, TY_FUNC,
    TY_STRUCT, TY_UNION
} TypeKind;

/* A member of a struct or union, a bit-field included. */
typedef struct Member {
    const char *name;
    Type *ty;
    Token *tok;
    int offset; /* in bytes; for a bit-field, the unit's offset */
    int bit_width; /* 0: not a bit-field */
    int bit_offset; /* in the unit, from its least significant bit */
    int is_flex; /* a flexible array member, `T name[]`, at the end */
    int align_req; /* the member's own `aligned' value, 0 when none */
    struct Member *next;
} Member;

struct Type {
    TypeKind kind;
    int size;  /* in bytes; an array's is len * the element's; void and functions 0 */
    int align;
    Type *base;    /* TY_PTR: what it points to; TY_ARRAY: the element; TY_FUNC: the return type */
    int array_len; /* TY_ARRAY */
    Type **params; /* TY_FUNC: the parameters' types */
    int nparams;
    int is_oldstyle; /* TY_FUNC, an empty '()': the arguments are not checked */
    int is_variadic; /* TY_FUNC, ends with ', ...' */
    int is_unsigned; /* TY_BOOL to TY_LONG: an unsigned type (_Bool is) */
    int unsized;     /* TY_ARRAY: a [] placeholder; the initializer fills array_len */
    Node *vla_node;  /* TY_ARRAY, a non-constant size's expression (a VLA dim); NULL when constant */
    Obj *vla_saved;  /* a VLA typedef's type: the typedef's Obj, whose hidden slot holds the byte count saved each time the typedef declaration is reached (C99 6.7.7p3) */
    /* TY_STRUCT, TY_UNION: size and align are set when the type is completed */
    struct Member *members;
    const char *tag; /* the tag's name, or NULL */
    int is_complete;
    int galign; /* TY_STRUCT/TY_UNION, gcc's alignment */
    int has_fam; /* TY_STRUCT, a member is a flexible array */
    int is_const;    /* a qualified type */
    int is_volatile;
    Type *origin;    /* the unqualified type this is a copy of, or NULL */
    struct Type *gc_next; /* the parse-time type list, for ty_gc_free */
};

extern Type *ty_void;
extern Type *ty_bool;
extern Type *ty_char, *ty_uchar;   /* char is signed char */
extern Type *ty_short, *ty_ushort;
extern Type *ty_int, *ty_uint;
extern Type *ty_long, *ty_ulong;
extern Type *ty_llong, *ty_ullong; /* 8 bytes, aligned to 4 */
extern Type *ty_float, *ty_double, *ty_ldouble; /* long double */
Type *pointer_to(Type *base);
Type *array_of(Type *base, int len);
Type *func_type(Type *ret, Type **params, int nparams, int is_oldstyle, int is_variadic);
Type *ty_new(void); /* type allocation linked into the parse-time GC list */
void ty_gc_free(void);
int is_complete_ty(Type *t); /* void, unsized array, incomplete struct/union: 0 */
int is_integer(const Type *ty);    /* TY_BOOL to TY_LLONG */
int is_fp(const Type *ty);         /* TY_FLOAT or TY_DOUBLE; + TY_LDOUBLE */
int fp_is_double(const Type *ty);  /* TY_DOUBLE or TY_LDOUBLE */
int is_scalar(const Type *ty);     /* an integer or a pointer */
Type *promote(Type *ty);           /* the integer promotions (C99 6.3.1.1) */
Type *common_type(Type *a, Type *b); /* the usual arithmetic conversions of two integer types (6.3.1.8) */
Node *convert(Node *e, Type *ty);    /* the parser's conversions: an ND_CAST, or e itself */
int is_pointer(const Type *ty); /* TY_PTR (an array is not; it decays first) */
int same_type(const Type *a, const Type *b); /* unqualified; a pointer's pointee quals count */
Type *unqualified(Type *t); /* the type its qualifiers are removed from */
/* After a struct/union is completed, refresh any cached qualified copies of it. */
void type_refresh_qualified(Type *t);
Type *qualified(Type *t, int is_const, int is_volatile); /* a qualified copy (arrays: on the element) */
char *type_name(Type *t); /* a new string: `struct S`, `union U`, `struct <anonymous>` */
void types_init(void); /* sets every ty_ above; call before using them */

/* ------------------------------------------------------------ parse.c */

typedef enum {
    /* expressions */
    ND_NUM,     /* val */
    ND_VAR,     /* var */
    ND_CALL,    /* func (the function's Obj), args (a list through next), nargs */
    ND_ADDR,    /* &lhs (also an array's decay to a pointer) */
    ND_DEREF,   /* *lhs */
    ND_NEG,     /* -lhs */
    ND_BITNOT,  /* ~lhs */
    ND_NOT,     /* !lhs */
    ND_ADD, ND_SUB, ND_MUL, ND_DIV, ND_MOD, ND_SHL, ND_SHR,
    ND_BITAND, ND_BITOR, ND_BITXOR,
    ND_EQ, ND_NE, ND_LT, ND_LE, /* a > b is built as b < a, a >= b as b <= a */
    ND_LOGAND, ND_LOGOR,
    ND_COND,    /* cond ? then : els */
    ND_COMMA,   /* lhs, rhs */
    ND_CAST,    /* lhs converted to ty (every implicit conversion too) */
    ND_ASSIGN,  /* lhs = rhs */
    ND_ASSIGN_OP, /* lhs op= rhs; op is ND_ADD ... ND_BITXOR (pointer steps already scaled in rhs) */
    ND_PRE_INC, ND_PRE_DEC, ND_POST_INC, ND_POST_DEC, /* the step in val */
    /* statements */
    ND_BLOCK,     /* body (a list through next) */
    ND_EXPR_STMT, /* lhs */
    ND_NULL_STMT,
    ND_IF,        /* cond, then, els (NULL when none) */
    ND_WHILE,     /* cond, body */
    ND_DO,        /* body, cond */
    ND_FOR,       /* init (a statement or NULL), cond (or NULL), inc (an expression or NULL), body */
    ND_BREAK, ND_CONTINUE,
    ND_RETURN,    /* lhs (NULL for none) */
    ND_SWITCH,    /* cond, body; args: the ND_CASE and ND_DEFAULT, in source order */
    ND_CASE,      /* val: the constant, converted to the switch's type; body: the stmt after */
    ND_DEFAULT,   /* body: the stmt after */
    ND_LABEL,     /* tok: the name; body: the stmt after */
    ND_GOTO,      /* tok: the label's name */
    ND_VLASIZE,   /* sizeof of a variably modified type; ty, var (saved bound) */
    ND_INIT,      /* a local's initializer: var and the initializer's tree */
    ND_MEMBER,    /* e.m and p->m; lhs the struct, member the Member */
    ND_VA_START,  /* __builtin_va_start(l, last); lhs = l, rhs = last */
    ND_VA_ARG,    /* __builtin_va_arg(l, T); lhs = l, ty = T */
    ND_VA_END,    /* __builtin_va_end(l); lhs = l */
    ND_COMPLIT,   /* (T){...}: var the new object, init_tree the initializer */
} NodeKind;

struct Node {
    NodeKind kind;
    Type *ty;    /* expressions: the type */
    Token *tok;  /* for errors */
    Node *next;  /* in a list */
    Node *lhs, *rhs;
    Node *cond, *then, *els, *init, *inc, *body;
    Node *args;
    int nargs;
    int64_t val;
    NodeKind op; /* ND_ASSIGN_OP */
    int is_unsigned_cmp; /* ND_LT, ND_LE: compare unsigned (pointers) */
    Member *member; /* ND_MEMBER */
    Obj *var;       /* ND_VAR, ND_INIT */
    Initializer *init_tree; /* ND_INIT: the initializer's tree */
    Obj *func;   /* ND_CALL */
    Block *block; /* lowered: ND_CASE, ND_DEFAULT, ND_LABEL's block */
    Block *cblock; /* lowered: ND_CASE, ND_DEFAULT's compare block (the chain) */
};

struct Obj {
    const char *name;
    Type *ty;
    Token *tok;
    Obj *next;       /* the program's globals and functions, in order; or a function's locals */
    int is_local;
    int is_byref;    /* a struct or union parameter: the slot holds its address */
    int is_function;
    int is_definition; /* a function with a body */
    int is_typedef;    /* a typedef name: ty is the type it stands for */
    int is_enum_const; /* an enum constant; enum_val is its value */
    int is_static;     /* internal linkage (a file-scope static, or a static local) */
    int all_inline;    /* all its file-scope decls in its file are `inline` (C99 6.7.4p7) */
    int has_extern;    /* one of its file-scope decls in its file is `extern` */
    const char *ext_name; /* a function whose declarations are all `inline` and no
                             `extern` (C99 6.7.4p7) is private for calls, but C99 6.2.2p5:
                             its address names the external definition, this */
    int is_extern;     /* file-scope, declared with `extern` (not a definition) */
    int is_register;   /* a local or parameter declared `register` */
    Obj *storage;      /* for a `static` local, the file-scope global holding it */
    Node *vla_bound;   /* a VLA parameter's outer bound expression: run at entry, then dropped */
    int vla_base_slot; /* a VLA local's hidden slots: base and byte count (slot+1, 0 = none) */
    int vla_bytes_slot;
    int32_t enum_val;
    /* functions */
    Obj *params;     /* the parameters, in order, through next (they are also in locals) */
    Obj *locals;     /* every local, parameters included, through next */
    Node *body;
    /* locals: set by lower */
    int slot;
    /* globals: the initial bytes (ty->size of them), or NULL for zeros */
    uint8_t *init;
    Reloc *relocs;   /* globals: the address constants in init, in order */
    /* functions: the labels, in their own name space; block set by lower */
    struct Label *labels;
};

/* An address constant in a global's initial bytes: the word at offset is sym's address + addend
 *. */
struct Reloc {
    int offset;
    const char *sym; /* the C name of a global */
    int addend;
    Reloc *next;
};

/* the initializer tree: one node per
 * subobject. expr: a scalar's value, or a struct or union value (NULL: not given);
 * children: an array's elements or a struct's or union's members, in order (NULL for
 * a scalar); for a union, active: the index of the initialized member, -1 for none. */
struct Initializer {
    Type *ty;
    Token *tok;
    Node *expr;
    int64_t sval; /* with has_val, the folded value; expr is then 0 */
    int has_val;
    Initializer **children; /* an array of nchildren */
    int nchildren;
    int active;
};

/* AST teardown (main.c). init_tree_free frees a discarded tree whole,
 * expr included; node_free frees a statement or expression tree. */
void node_free(Node *n);
void obj_free(Obj *o); /* parse.c frees an orphaned prototype's params */
void init_tree_free(Initializer *in);

/* A pointer to a case or default node; the node itself stays in the
 * statement list, so the switch keeps its own list of these. */
struct CRef {
    Node *n;
    struct CRef *next;
};

/* A function's label; block is set by the lowering. */
struct Label {
    const char *name;
    int len;
    Token *tok;
    Block *block;
    struct Label *next;
};

/* The program's globals and functions, in source order. Errors end the program. */
Obj *parse(Token *tok);
void parser_reset(void); /* a new translation unit: fresh file scope */
/* after parse, the tokens no longer reachable from the Obj tree go back to
 * the pool; returns the surviving (relinked) chain, which may be NULL. */
Token *tok_sweep(Obj *o, Token *toks);

/* The function's labels (stmt.c): before and after parsing the body, and the
 * lowered label blocks, for goto and label. */
void stmt_labels_reset(void);
void stmt_labels_check(Obj *f);
Block *label_block(Obj *f, const Token *t);
void label_set_block(Obj *f, const Token *t, Block *b);
/* The value of a constant expression (wraps like int); an error if it isn't constant. */
int64_t eval_const(Node *node); /* 64 bits */

/* ------------------------------------------------------------ ir.c */

typedef enum {
    IR_CONST, IR_COPY, IR_SLOT, IR_GLOBAL,
    IR_ADD, IR_SUB, IR_MUL, IR_DIVS, IR_DIVU, IR_MODS, IR_MODU,
    IR_AND, IR_OR, IR_XOR, IR_SHL, IR_SHR, IR_SAR,
    IR_MULHU, /* the high half of an unsigned 32x32 multiply */
    IR_EQ, IR_NE, IR_LTS, IR_LES, IR_LTU, IR_LEU,
    IR_NEG, IR_NOT,
    IR_SEXT, IR_ZEXT, /* d = a's low size bytes (1 or 2), sign- or zero-extended */
    IR_SEXT64, IR_ZEXT64, /* d (wide) = a (narrow) sign- or zero-extended */
    IR_TRUNC64, /* d (narrow) = the low word of a (wide) */
    IR_LOAD, IR_STORE,
    IR_MEMCPY, /* a's bytes <- b's bytes, imm bytes, in units of size */
    IR_ZERO, /* a's imm bytes = 0, in units of size */
    IR_CALL, IR_CALLI, /* calli: the callee's address in a */
    IR_VASTART, /* d = the address just after the named parameters' words */
    IR_RET, IR_JMP, IR_BR, /* the terminators */
    IR_PHI, /* d = phi [from_0 args_0] ... [from_n-1 args_n-1] */
    IR_GETSP, /* d = the current stack pointer */
    IR_SETSP, /* the stack pointer = a (a VLA's block exit moves it back) */
} IrOp;

struct IrInst {
    IrOp op;
    int d, a, b;    /* virtual registers; -1 when unused */
    int d2;         /* the high word of a 64-bit result (IR_CALL, IR_CALLI); the high of the return (IR_RET) */
    int size : 4;   /* bitfields, so the struct is 88 bytes, not 112. IR_LOAD, IR_STORE: 1, 2 or 4; IR_SEXT, IR_ZEXT: 1 or 2 */
    unsigned is_signed : 1; /* IR_LOAD */
    unsigned is_volatile : 1; /* IR_LOAD, IR_STORE through a volatile lvalue */
    unsigned is_variadic : 1; /* IR_CALL, IR_CALLI: the callee ends with ', ...' */
    int slot;       /* IR_SLOT */
    int nargs;
    int64_t imm;    /* IR_CONST (64-bit when d is wide); IR_LOAD, IR_STORE: the offset */
    const char *sym; /* IR_GLOBAL, IR_CALL: the C name */
    int *args;      /* IR_CALL */
    Block *target, *target2; /* IR_JMP, IR_BR */
    Block **from;   /* IR_PHI: the predecessor each args[k] comes from */
    IrInst *next;
};

struct Block {
    int id;          /* from 0, in the order made */
    IrInst *first, *last;
    Block *next;     /* the function's blocks, in output order */
    Block *prev;     /* the block before it, so place() is O(1); stale after
                      * the opt passes drop blocks (place runs only in lower) */
    /* the control flow, recomputed by ir_cfg */
    Block *succs[2];        int nsuccs;         /* the successors (one when the BR is to itself) */
    Block **preds;          int npreds, pcap;   /* the predecessors, in list order (pcap the capacity) */
    Block **psort;          int spcap;          /* the same preds by descending rpo, for the dominator fold only;
                                                 * preds[] keeps its order because phi args are coupled to it (opt.c:732) */
    int rpo;                /* the reverse postorder number, -1 when unreachable */
    int cfg_seen;           /* the ir_cfg stamp, 0 when unseen; a scratch for the dfs */
    Block *idom;            Block **kids; int nkids, kcap; /* the immediate dominator (the entry has none), the dominator tree */
    Block **df;             int ndf, dcap;      /* the dominance frontier, in list order (dcap the capacity) */
    IrInst *cut;            /* a scratch: ssa_unssa's instruction before the terminator, NULL when the terminator is first */
};

typedef struct {
    int size, align;
} IrSlot;

struct IrFunc {
    const char *name;
    int is_static;   /* internal linkage, so no .global */
    int nparams;
    int *params;     /* the virtual register of each parameter at entry */
    IrSlot *slots;
    int nslots;
    int cslots;      /* the slots array's capacity: growth is geometric, not by one */
    int cwide;       /* the wide array's capacity, same reason */
    int nvregs;
    int is_variadic; /* the definition ends with ', ...' */
    int *wide;       /* 1 for a 64-bit virtual register (w%d in the dump) */
    Block *blocks;   /* the first is the entry */
    Block *last_block;
    int returns_value;
    Block **rpo_order; /* the reachable blocks, [0..nreach) */
    int nreach, rcap;  /* rcap the rpo_order capacity, kept across calls */
    int cfg_ok;        /* preds/kids/df/rpo match the blocks; ir_cfg sets, others clear */
    IrFunc *next;
};

struct IrGlobal {
    const char *name;
    int is_static;   /* internal linkage, so no .global */
    int size, align;
    uint8_t *init;   /* size bytes, or NULL for zeros */
    Reloc *relocs;   /* the address constants in init, in order */
    IrGlobal *next;
};

struct IrProgram {
    IrFunc *funcs;
    IrGlobal *globals;
};

IrFunc *ir_new_func(IrProgram *prog, const char *name);
Block *ir_new_block(IrFunc *f);             /* appended to f's blocks */
int ir_new_vreg(IrFunc *f);
int ir_new_vreg64(IrFunc *f); /* a 64-bit virtual register */
int ir_new_slot(IrFunc *f, int size, int align);
IrInst *ir_emit(Block *b, IrOp op);         /* appended to b; d, a, b set to -1 */
int ir_is_terminator(IrOp op);
void ir_dump(const IrProgram *prog, FILE *out);
void ir_dump_cfg(const IrProgram *prog, FILE *out); /* --ir-after's dump: --ir's, with phis and the control flow line */
void ir_inst_regs(IrInst *i, int writes[2], int *nwrites, int *reads, int *nreads); /* the registers an instruction writes and reads */

/* ------------------------------------------------------------ lower.c */

IrProgram *lower(Obj *objs);

/* ------------------------------------------------------------ legal.c */

/* replace every wide register by a low and a high 32-bit one. */
void legalize(IrProgram *prog);

/* ------------------------------------------------------------ emit.c */

void emit_object(const IrProgram *prog, FILE *out); /* the file's assembly for b32as -c */

/* ------------------------------------------------------------ ssa.c */
extern int ir_trace; /* --ir-trace: mem2reg prints one line to stderr per promoted variable */
void ssa_unreach(IrFunc *f); /* drop the blocks the entry can't reach; the entry keeps no preds */
void ssa_mem2reg(IrFunc *f); /* the slots' words become variables; phis and the copies */
int ir_ids_used(void); /* the program-wide block-id space */
void ssa_m2r_release(void); /* free the shared phi-worklist buffers */
void ssa_unssa(IrFunc *f); /* the phis become copies in the predecessor blocks, through t's */
void fold_pass(IrFunc *f);  /* the constants, the identities, the branches on constants */
void copy_pass(IrFunc *f);  /* the uniform phis become copies; the copies are removed */
void dce_pass(IrFunc *f);   /* the roots and the registers live through them; the rest goes */

/* ------------------------------------------------------------ opt.c */

/* the IR passes' driver (no passes yet), the control flow and the verifier. */
extern int opt_no_verify;       /* --no-verify: the IR verifier runs not */
extern int opt_level, opt_limit; /* -O0/-O1; --opt-limit=N: the first N functions (-1: all) */
extern int opt_unroll;           /* --unroll=N: the factor small counted loops unroll by (0, 2, 4) */
extern const char *opt_skip;    /* --skip=LIST: the -O1 passes that don't run */
int opt_pass(const char *name); /* >= 0: the -O1 pass's number, -1: no such pass */
extern const char *const opt_pass_names[]; /* --ir-after names the valid passes */
void ir_cfg(IrFunc *f);  /* successors, rpo, preds, idom, the dominator tree, df */
void ir_verify(IrFunc *f, const char *pass); /* the verifier's rules 1-5 */
void opt_run(IrFunc *f, int upto); /* f's -O1 passes up to (not including) upto */
void opt_program(IrProgram *prog); /* after legalize, before the back end */

#endif
