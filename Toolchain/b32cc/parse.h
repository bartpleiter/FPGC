/* parse.h: what the four parser files (parse.c, decl.c, expr.c, stmt.c) share. */
#ifndef B32CC_PARSE_H
#define B32CC_PARSE_H

#include "b32cc.h"

/* A name in a scope: its own link, so that an Obj's next is left for the
 * function's locals list. */
typedef struct NameEnt {
    Obj *obj;
    struct NameEnt *next;
} NameEnt;

/* The kind of a tag (3b: only enum). */
typedef enum { TAG_ENUM, TAG_STRUCT, TAG_UNION } TagKind;

/* A tag in a scope (3b: enum only). */
typedef struct TagEnt {
    const char *name; /* NUL-terminated */
    int len;
    TagKind kind;
    Type *ty;
    struct TagEnt *next;
} TagEnt;

typedef struct Scope {
    struct Scope *outer;
    NameEnt *first; /* the names of this scope, in the order declared */
    NameEnt **tail; /* where the next name links on (O(1) append) */
    TagEnt *tags;   /* the tags of this scope */
    NameEnt **ht;   /* open hash of the names, from the first declaration on */
    int hsz, hcnt;  /* slots, and how many are in use */
} Scope;

/* The parser's state (parse.c). */
extern Token *tok;   /* the current token */
extern Scope *scope;
extern Obj *curfunc; /* the function being parsed; its locals */
extern Obj *prog_objs; /* the file-scope object list (a block's extern/static appends here) */
extern Obj **prog_tail;


/* The token helpers (parse.c). */
void advance(void);
Node *new_node(NodeKind kind);
void expect(const char *s);
void __attribute__((noreturn)) not_supported(const char *feature);
void __attribute__((noreturn)) name_not_supported(Token *t);

/* The scopes (parse.c). */
void scope_push(void);
void scope_pop(void);
Obj *lookup(const char *s, int len);
void declare(Obj *o);
TagEnt *lookup_tag(const char *s, int len); /* from the innermost scope out */
void declare_tag(const char *s, int len, TagKind kind, Type *ty, Token *tok);

/* The declarations (decl.c). */

/* The storage class of a declaration's specifiers. typedef and the other four are
 * mutually exclusive. */
#define SC_NONE 0
#define SC_TYPEDEF 1
#define SC_STATIC 2
#define SC_EXTERN 3
#define SC_AUTO 4
#define SC_REGISTER 5

int is_type_keyword(const Token *t);
int is_unsupported_kw(const Token *t); /* a C11 keyword b32cc lacks */
int is_type_name(const Token *t);   /* an identifier whose innermost declaration is a typedef */
int is_decl_start(const Token *t);  /* a type keyword, enum, typedef, or a typedef name */
int is_type_name_start(const Token *t); /* a type keyword, enum, or a typedef name */
Type *parse_declspec(int *sclass, int *is_inline); /* NULL where none is allowed */
int parse_attrs(void); /* the attribute lists at the tok, classified; returns the aligned request */
Type *parse_declarator(Type *base, const char **name, Token **ntok, int *unsized,
                       int in_param); /* name may come back empty (unnamed) */
extern Obj *func_params_target; /* the definition reparse's parameters go there */
extern Obj **vla_bound_params; /* the parameter list being parsed; a bound may name its params */
extern int has_vla_dim(Type *t); /* any VLA dimension at any depth? */
Type *parse_type_name(void);
Node *parse_compound_literal(Type *ty, Token *t); /* (T){...}, after the ')' */
Node *parse_declaration(void);
void parse_func_one(const char *name, Token *ntok, Type *ty, int sclass, int is_inline,
                     Type *base); /* a function declaration (prototype) */
void parse_params(Obj *f, Type *ret);
void declare_name(Obj *o); /* the scope-only declaration (parameters, typedefs, enum constants) */
void declare_file(Obj *o);
void name_hash_enter(Scope *sc, NameEnt *e); /* add e to the scope's hash */
NameEnt *name_find(Scope *sc, const char *n); /* an exact name in one scope (the duplicate check) */
void parse_global_decl(Type *base, int sclass, int is_inline, Obj **progt, Obj ***tail);

/* The expressions (expr.c). */
Obj *take_strings(void); /* the string literals' anonymous globals, in order */
Node *require_value(Node *e);
void require_scalar(Node *e); /* the operand is read as a value: no structs */
int fits(Type *ty, Node *e);
void check_assignable(Type *ty, Node *e, Token *at, const char *what); /* the one compatibility error (docs 696) */
Node *new_const(int32_t v, Type *ty, Token *t);
Node *parse_cond(void);
Node *parse_assign(void);
Node *parse_expr(void);
int is_const(Node *n);

/* The statements (stmt.c). */
Node *parse_compound(void);

#endif
