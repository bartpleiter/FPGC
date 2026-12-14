/* decl.c: the declarations: declspecs, declarators, parameters, and initializers. */
#include "b32cc.h"
#include "parse.h"
#include <stdlib.h>
#include <string.h>

/* One of the type keywords (any declaration starts with one). */
int is_type_keyword(const Token *t) {
    return tok_is(t, "void") || tok_is(t, "char") || tok_is(t, "short") || tok_is(t, "int") ||
           tok_is(t, "long") || tok_is(t, "signed") || tok_is(t, "unsigned") ||
           tok_is(t, "_Bool") || tok_is(t, "float") || tok_is(t, "double");
}

/* a C11/C23 keyword b32cc does not support: named in the error. */
int is_unsupported_kw(const Token *t) {
    if (t->kind != TK_IDENT && t->kind != TK_KEYWORD)
        return 0;
    if (t->len < 7 || t->loc[0] != '_') /* every word starts with '_', shortest is "_Atomic" (7) */
        return 0;
    static const char *bad[] = { "_Generic", "_Alignof", "_Alignas", "_Static_assert",
        "_Noreturn", "_Atomic", "_Thread_local", "_Complex", "_Imaginary", 0 };
    for (int k = 0; bad[k]; k++) {
        const char *w = bad[k];
        size_t n = strlen(w);
        if (t->len == (int)n && !memcmp(t->loc, w, n))
            return 1;
    }
    return 0;
}

/* GNU: __typeof / __typeof__: a type spelled from an
 * expression or a type name, in any position a type may stand. */
int is_typeof_kw(const Token *t) {
    return t->kind == TK_IDENT &&
           ((t->len == 8 && !memcmp(t->loc, "__typeof", 8)) ||
            (t->len == 10 && !memcmp(t->loc, "__typeof__", 10)));
}

/* A typedef name: an identifier whose innermost declaration (a variable of
 * the same name in an inner scope hides it, as any name does) is a typedef. */
int is_type_name(const Token *t) {
    if (t->kind != TK_IDENT)
        return 0;
    Obj *o = lookup(t->loc, t->len);
    return o && o->is_typedef;
}

/* A declaration starts (at file scope, at a block item, in a for's first
 * clause) with a type keyword, a storage class, enum, typedef, or a typedef name. */
int is_decl_start(const Token *t) {
    return is_type_keyword(t) || tok_is(t, "enum") || tok_is(t, "struct") ||
           tok_is(t, "union") || tok_is(t, "typedef") || is_type_name(t) ||
           is_typeof_kw(t) ||
           tok_is(t, "static") || tok_is(t, "extern") || tok_is(t, "auto") ||
           tok_is(t, "register") || tok_is(t, "inline") || tok_is(t, "const") ||
           tok_is(t, "volatile") || tok_is(t, "restrict") ||
           (t->len == 13 && !memcmp(t->loc, "__attribute__", 13));
}

/* A type name (after sizeof's '(' and for a cast) starts with a type keyword,
 * enum, typedef (rejected by parse_declspec), or a typedef name. */
int is_type_name_start(const Token *t) {
    /* a qualifier may start a cast: (const int *)0 */
    return is_type_keyword(t) || tok_is(t, "enum") || tok_is(t, "struct") ||
           tok_is(t, "union") || tok_is(t, "typedef") || is_type_name(t) ||
           tok_is(t, "const") || tok_is(t, "volatile") || is_typeof_kw(t);
}

/* The declaration specifiers: each keyword counted, in any order, then the table: one `char` gives
 * char or unsigned char; `short` (with `int` optional) gives short or unsigned
 * short; `long` (with `int` optional) gives long or unsigned long; `int` alone
 * (or `signed int`) gives int or unsigned int; `unsigned` alone gives unsigned
 * int; `void` alone gives void. `signed` alone, any other mix, or a repeat is
 * an invalid combination. Two `long`s and `_Bool` are not supported yet.
 * sclass: the storage-class specifier, if any (3b: typedef); the caller
 * passes NULL where none is allowed (a type name, a parameter). */
/* The value of an enumerator's constant expression: it must be constant,
 * and it must fit in int (an unsigned value above 0x7FFFFFFF does not). */
static int32_t enum_value(Token *ctok, Node *e) {
    if (!is_const(e) || is_fp(e->ty)) /* an enumeration constant needs an integer
        constant expression (C99 6.6p6); a double is not one, however constant */
        error_at(e->tok, "enumerator value is not constant");
    int64_t v = eval_const(e);
    if (v < INT32_MIN || v > INT32_MAX) /* and it must fit in int, an unsigned
        64-bit value above 0x7FFFFFFF included */
        error_at(ctok, "enumerator value does not fit in 'int'");
    return (int32_t)v;
}

/* An enum specifier (the tok is the 'enum'): the (optional) tag, then either
 * a constant list or nothing. With a list: the tag is defined (or an error),
 * and the constants are declared in the current scope as soon as they are
 * read. Without one: the tag must already be defined (innermost). The type is
 * exactly ty_uint or ty_int: unsigned if no constant is negative. Returns the
 * type, or NULL if no type was read (a bare 'enum'). */
static Type *parse_enum_spec(void) {
    advance(); /* the 'enum' */
    parse_attrs(); /* an attribute here does nothing (an enum's type is the exact int) */
    const char *tag = NULL;
    int taglen = 0;
    Token *tagtok = NULL;
    if (tok->kind == TK_IDENT) {
        tagtok = tok;
        tag = xstrndup(tok->loc, (size_t)tok->len);
        taglen = tok->len;
        advance();
    }
    if (!(tok->len == 1 && tok->loc[0] == '{')) {
        if (!tag)
            return NULL; /* an 'enum' with neither a tag nor a list */
        TagEnt *te = lookup_tag(tag, taglen);
        if (!te)
            error_at(tagtok, "unknown enum '%s'", tag);
        if (te->kind != TAG_ENUM)
            error_at(tagtok, "'%s' is not an enum", tag);
        return te->ty; /* the exact type, as defined */
    }
    advance(); /* the '{' */
    int val = 0;
    int any = 0; /* a constant read: the first unassigned one is 0, not 0+1 */
    int any_negative = 0;
    for (;;) {
        if (!(tok->kind == TK_IDENT))
            error_at(tok, "empty enum");
        Token *ctok = tok;
        const char *nm = tok->loc;
        int nlen = tok->len;
        advance();
        if (tok->len == 1 && tok->loc[0] == '=') {
            advance();
            val = enum_value(ctok, parse_assign());
        } else if (any) {
            if (val == INT32_MAX) /* the next value, val + 1, overflows int */
                error_at(ctok, "enumerator value does not fit in 'int'");
            val++;
        }
        any = 1;
        Obj *o = xcalloc(1, sizeof *o);
        o->name = xstrndup(nm, (size_t)nlen);
        o->tok = ctok;
        o->ty = ty_int;
        o->is_enum_const = 1;
        o->enum_val = val;
        declare_name(o);
        if (val < 0)
            any_negative = 1;
        if (tok->len == 1 && tok->loc[0] == ',') {
            if (tok->next && tok->next->len == 1 && tok->next->loc[0] == '}') {
                advance(); /* the ',' */
                break; /* a trailing comma */
            }
            advance();
            continue;
        }
        break;
    }
    expect("}");
    parse_attrs(); /* after the '}', likewise */
    Type *ety = any_negative ? ty_int : ty_uint;
    if (tag)
        declare_tag(tag, taglen, TAG_ENUM, ety, tagtok);
    return ety;
}

static Type *parse_struct_spec(int is_union);

/* The tag the last struct or union specifier referred to, when it had no
 * list: parse_declaration and parse_global_decl use it to make a bare
 * `struct S;` declare S incomplete in the current scope. */
static const char *spec_tag;
static int spec_tag_len;
static TagKind spec_tag_kind;
static Token *spec_tag_tok;
static int spec_tag_outer;

/* the attributes that change nothing a correct program can
 * observe: accepted wherever gcc accepts them, and ignored. Each is also
 * accepted in its __name__ spelling. */
static const char *attr_ignore[] = {
    "noreturn", "unused", "used", "const", "pure", "format", "format_arg",
    "nonnull", "returns_nonnull", "warn_unused_result", "deprecated", "malloc",
    "always_inline", "noinline", "cold", "hot", "nothrow", "leaf", "artificial",
    "flatten", "may_alias", "sentinel", "unavailable", "fallthrough", 0 };

/* `packed` is accepted at the two positions
 * parse_struct_spec allows (after the struct/union keyword of a definition
 * and after its '}') and its token is kept there for the finished-layout
 * check; everywhere else it is refused like any other unknown attribute. */
static int attr_packed_ok; /* 1 only around those two calls */
static Token *attr_packed_tok;

/* the `aligned` value the last parse_attrs saw, for the
 * conflict check where two lists meet at one entity: 0 when none, else the
 * value gcc counts — a bare `aligned' or `aligned()' is __BIGGEST_ALIGNMENT__,
 * 16, where b32cc applies 4. */
static int attrs_align_val;

/* the one attribute parser, called from every place gcc
 * accepts __attribute__((...)): it parses any number of lists at the current
 * token, classifies each attribute, and returns the alignment `aligned'
 * asks for (the greatest, 0 when there is none or no aligned). N must be a
 * power of two up to 4; bare `aligned' is 4. Everything not on the ignore
 * list is refused at its name. */
int parse_attrs(void) {
    int want = 0;
    int cval = 0; /* the aligned value seen, for the conflict check */
    while (tok->kind == TK_IDENT && tok->len == 13 &&
           !memcmp(tok->loc, "__attribute__", 13)) {
        Token *at = tok;
        advance(); /* the name */
        if (!tok_is(tok, "("))
            error_at(at, "expected '(' after __attribute__");
        advance(); /* the first '(' */
        int inner = 0;
        if (tok_is(tok, "(")) {
            advance(); /* the second one of ((...)) */
            inner = 1;
        }
        for (;;) {
            if (tok->kind == TK_EOF)
                error_at(at, "unterminated __attribute__");
            if (tok_is(tok, ")"))
                break; /* the end of this list; the ')' is consumed below */
            char c0 = tok->loc[0]; /* a word, so a keyword like `const' is one */
            if (!((c0 >= 'a' && c0 <= 'z') || (c0 >= 'A' && c0 <= 'Z') || c0 == '_'))
                error_at(tok, "expected an attribute name");
            Token *ntok = tok;
            const char *nm = tok->loc;
            int nl = tok->len;
            /* gcc treats name and __name__ as the same
             * attribute; strip the __ pair, then classify the base name —
             * ignored, aligned and refused alike. */
            const char *base = nm;
            int bl = nl;
            if (nl > 4 && nm[0] == '_' && nm[1] == '_' &&
                nm[nl - 2] == '_' && nm[nl - 1] == '_') {
                base += 2;
                bl -= 4;
            }
            int is_al = bl == 7 && !memcmp(base, "aligned", 7);
            advance();
            int req = 0;
            int bare = 0; /* a bare `aligned' or `aligned()' */
            if (tok_is(tok, "(")) {
                advance(); /* the '(' of the argument list */
                if (is_al) {
                    if (tok_is(tok, ")")) {
                        req = 4; /* bare aligned() */
                        bare = 1;
                        advance(); /* the ')' of the argument list */
                    }
                    else {
                        Node *e = parse_cond();
                        if (!is_const(e))
                            error_at(e->tok, "alignment must be a constant");
                        req = (int)eval_const(e);
                        expect(")");
                    }
                } else {
                    int d = 1; /* the arguments of the others are skipped */
                    while (d) {
                        if (tok->kind == TK_EOF)
                            error_at(at, "unterminated __attribute__");
                        if (tok_is(tok, "("))
                            d++;
                        else if (tok_is(tok, ")"))
                            d--;
                        advance();
                    }
                }
            } else if (is_al) {
                req = 4; /* bare `aligned', no parentheses */
                bare = 1;
            }
            if (is_al) {
                if (req <= 0 || (req & (req - 1)))
                    error_at(ntok, "alignment must be a power of two");
                if (req > 4)
                    error_at(ntok, "alignment above 4 is not supported");
                /* two `aligned' with different values on
                 * one entity are refused; a bare one counts as gcc's 16 */
                int cv = bare ? 16 : req;
                if (cval && cval != cv)
                    error_at(ntok, "conflicting 'aligned' attributes");
                cval = cv;
                if (req > want)
                    want = req;
            } else {
                int ok = 0;
                for (const char **p = attr_ignore; *p; p++) {
                    size_t w = strlen(*p);
                    if ((int)w == bl && !memcmp(base, *p, w))
                        ok = 1;
                }
                /* a refused attribute is refused in both
                 * spellings, under its base name; `packed` alone is kept for
                 * parse_struct_spec's layout check where it is allowed. */
                if (!ok) {
                    if (attr_packed_ok && bl == 6 && !memcmp(base, "packed", 6))
                        attr_packed_tok = ntok;
                    else
                        error_at(ntok, "attribute '%.*s' is not supported", bl, base);
                }
            }
            if (tok_is(tok, ",")) {
                advance();
                continue;
            }
            break;
        }
        if (!tok_is(tok, ")"))
            error_at(at, "unterminated __attribute__");
        advance(); /* the list's ')' */
        if (inner) {
            if (!tok_is(tok, ")"))
                error_at(at, "unterminated __attribute__");
            advance(); /* the outer ')' */
        }
    }
    attrs_align_val = cval;
    return want;
}

/* an aligned request among the declspecs, for the declarator loops to
 * apply to the type or object they declare and then consume. */
static int spec_attr_align;
static int spec_attr_align_val; /* its conflict value */

/* two `aligned' at one entity — one among the specifiers,
 * one after the declarator — must ask the same value gcc counts */
static void al_conflict(int a, int b, int aval) {
    if (a && b && aval != attrs_align_val)
        error_at(tok, "conflicting 'aligned' attributes");
}

/* the alignment gcc gives a type — for a struct or union,
 * its galign (packed: 1 unless `aligned' raises it); for anything else, its
 * own alignment. An array's is its element's. */
static int ty_galign(Type *t) {
    if (t->kind == TY_STRUCT || t->kind == TY_UNION)
        return t->galign;
    if (t->kind == TY_ARRAY)
        return ty_galign(t->base);
    return t->align;
}

/* a new type like t but aligned to at least a — the type
 * `aligned' gives to a typedef, a member or an object. It raises the alignment
 * only, never the size (a struct type specifier rounds the size itself); a
 * function type is never given one (a function is not aligned). */
static Type *ty_aligned_to(Type *t, int a) {
    if (a <= t->align)
        return t;
    Type *c = ty_new();
    *c = *t;
    c->align = a;
    /* gcc's alignment follows the raise (a packed type's galign, else
     * its own alignment, can only grow) */
    if ((c->kind == TY_STRUCT || c->kind == TY_UNION) && a > c->galign)
        c->galign = a;
    return c;
}

Type *parse_declspec(int *sclass, int *is_inline) {
    int c = 0, s = 0, i = 0, l = 0, sg = 0, u = 0, b = 0, v = 0;
    int q_const = 0, q_vol = 0; /* qualifiers, in any order */
    int sc = SC_NONE;
    int saw = 0;      /* a type specifier read: a keyword, a typedef name, ... */
    int saw_dbl = 0;  /* the `double` keyword alone so far (`double long`, 6.7.2p2) */
    int saw_dbl_long = 0; /* `double long` seen; a second `long` is invalid (6.7.2p2) */
    Type *tdty = NULL;  /* the type the typedef name stands for */
    Type *enumty = NULL; /* the type the enum specifier gave */
    Type *aggty = NULL;  /* the type the struct or union specifier gave */
    Token *first = tok;
    for (;;) {
        int kw = 0;
        if (tok->kind == TK_IDENT && tok->len == 13 &&
            !memcmp(tok->loc, "__attribute__", 13)) {
            int a = parse_attrs(); /* classified; aligned is kept for the declarator */
            /* a second list here is the same entity as the
             * first, so its value must match what is already kept */
            if (a && spec_attr_align && spec_attr_align_val != attrs_align_val)
                error_at(tok, "conflicting 'aligned' attributes");
            if (a > spec_attr_align) {
                spec_attr_align = a;
                spec_attr_align_val = attrs_align_val;
            }
            continue;
        } else if (tok_is(tok, "typedef")) {
            if (sc != SC_NONE)
                error_at(tok, "more than one storage class");
            if (!sclass)
                error_at(tok, "storage class not allowed here");
            sc = SC_TYPEDEF;
        } else if (tok_is(tok, "static")) {
            if (sc != SC_NONE)
                error_at(tok, "more than one storage class");
            if (!sclass)
                error_at(tok, "storage class not allowed here");
            sc = SC_STATIC;
        } else if (tok_is(tok, "extern")) {
            if (sc != SC_NONE)
                error_at(tok, "more than one storage class");
            if (!sclass)
                error_at(tok, "storage class not allowed here");
            sc = SC_EXTERN;
        } else if (tok_is(tok, "auto")) {
            if (sc != SC_NONE)
                error_at(tok, "more than one storage class");
            if (!sclass)
                error_at(tok, "storage class not allowed here");
            sc = SC_AUTO;
        } else if (tok_is(tok, "register")) {
            if (sc != SC_NONE)
                error_at(tok, "more than one storage class");
            if (!sclass)
                error_at(tok, "storage class not allowed here");
            sc = SC_REGISTER;
        } else if (tok_is(tok, "inline")) {
            if (is_inline)
                *is_inline = 1;
        } else if (tok_is(tok, "char")) {
            kw = 1;
            c++;
        } else if (tok_is(tok, "short")) {
            kw = 1;
            s++;
        } else if (tok_is(tok, "int")) {
            kw = 1;
            i++;
        } else if (tok_is(tok, "long")) {
            if (saw_dbl && !saw_dbl_long && !c && !s && !i && !sg && !u && !v && !b && l == 0) {
                tdty = ty_ldouble; /* 6.7.2p2: the specifiers come in any order, `double long` */
                saw_dbl_long = 1;
            } else if (saw_dbl && saw_dbl_long) {
                /* `double long long` is not a valid list (C99 6.7.2p2;
                 * errors/double_long_long.c; the `l == 0` test above does not
                 * catch a second `long`, which never increments `l`) */
                error_at(tok, "invalid combination of type specifiers");
            } else {
                kw = 1;
                l++;
            }
        } else if (tok_is(tok, "signed")) {
            kw = 1;
            sg++;
        } else if (tok_is(tok, "unsigned")) {
            kw = 1;
            u++;
        } else if (tok_is(tok, "_Bool")) {
            kw = 1;
            b++;
        } else if (tok_is(tok, "float") || tok_is(tok, "double")) { /* long double */
            if (l == 1 && tok_is(tok, "double") && !c && !s && !i && !sg && !u && !v && !b)
                tdty = ty_ldouble; /* `long double` (C99 6.7.2); saw is `long`'s */
            else if (saw || c || s || i || l || sg || u || v || b)
                error_at(first, "invalid combination of type specifiers");
            else {
                tdty = tok_is(tok, "float") ? ty_float : ty_double;
                saw_dbl = tok_is(tok, "double"); /* 6.7.2p2: `double long` comes next */
            }
            saw = 1;
        } else if (tok_is(tok, "void")) {
            kw = 1;
            v++;
        } else if (tok_is(tok, "enum")) {
            Type *e = parse_enum_spec(); /* consumed the specifier */
            if (e) {
                if (saw)
                    error_at(first, "invalid combination of type specifiers");
                enumty = e;
                saw = 1;
            }
            continue;
        } else if (tok_is(tok, "struct") || tok_is(tok, "union")) {
            spec_tag = NULL;
            spec_tag_outer = 0;
            Type *a = parse_struct_spec(tok_is(tok, "union")); /* consumed it */
            if (a) {
                if (saw)
                    error_at(first, "invalid combination of type specifiers");
                aggty = a;
                saw = 1;
            }
            continue;
        } else if (tok_is(tok, "const")) {
            q_const = 1;
        } else if (tok_is(tok, "volatile")) {
            q_vol = 1;
        } else if (tok_is(tok, "restrict")) { /* only after a '*' */
            error_at(tok, "invalid use of 'restrict'");
        } else if (is_unsupported_kw(tok)) {
            error_at(tok, "'%.*s' is not supported", tok->len, tok->loc);
        } else if (is_typeof_kw(tok) && !saw &&
                   tok->next && tok->next->kind == TK_PUNCT && tok->next->len == 1 &&
                   tok->next->loc[0] == '(') {
            /* GNU __typeof / __typeof__ (a type, not an expression): the
             * operand expression is NOT evaluated (as uthash uses it);
             * qualifiers of the operand's type are kept, as gcc keeps them */
            advance(); /* the name */
            advance(); /* the '(' */
            Type *tt;
            if (is_type_name_start(tok))
                tt = parse_type_name(); /* the type-name form: __typeof(int) */
            else {
                Node *e = parse_expr();
                tt = e->ty;
            }
            expect(")");
            tdty = tt;
            saw = 1;
            continue;
        } else if (tok->kind == TK_IDENT && !saw) {
            /* a typedef name, read only while no type specifier has been read */
            Obj *o = lookup(tok->loc, tok->len);
            if (o && o->is_typedef) {
                tdty = o->ty;
                saw = 1;
            } else
                break;
        } else
            break;
        if (kw && tdty)
            error_at(first, "invalid combination of type specifiers");
        if (kw)
            saw = 1;
        advance();
    }
    if (sclass)
        *sclass = sc;
    if (!saw)
        error_at(first, "expected a type name");
    Type *t = NULL;
    if (tdty)
        t = tdty; /* a typedef's type is the exact type it stands for */
    else if (enumty)
        t = enumty; /* an enum's type is exactly ty_uint or ty_int */
    else if (aggty)
        t = aggty; /* the struct or union type, as found or defined */
    else if (b) {
        if (b != 1 || c || s || i || l || sg || u || v)
            error_at(first, "invalid combination of type specifiers");
        t = ty_bool; /* a 1-byte unsigned integer */
    }
    if (!t) {
        if (v) {
            if (v != 1 || c || s || i || l || sg || u)
                error_at(first, "invalid combination of type specifiers");
            t = ty_void;
        } else if (c) {
            if (c != 1 || s || l || i || (sg && u))
                error_at(first, "invalid combination of type specifiers");
            t = u ? ty_uchar : ty_char;
        } else if (s) {
            if (s != 1 || l || (sg && u))
                error_at(first, "invalid combination of type specifiers");
            t = u ? ty_ushort : ty_short;
        } else if (l) {
            if (l > 2 || (sg && u)) /* l == 2 is long long */
                error_at(first, "invalid combination of type specifiers");
            if (l == 2)
                t = u ? ty_ullong : ty_llong;
            else
                t = u ? ty_ulong : ty_long;
        } else if (i || sg || u) {
            if (i > 1 || sg > 1 || u > 1 || (sg && u))
                error_at(first, "invalid combination of type specifiers");
            t = u ? ty_uint : ty_int;
        }
    }
    if (!t)
        error_at(first, "invalid combination of type specifiers");
    return q_const || q_vol ? qualified(t, q_const, q_vol) : t;
}

static int constant_addr(Node *e, Reloc *r);
static Initializer *init_new(Type *ty, Token *t); /* the initializer tree */
static void init_any(Initializer *n);
static void init_braced(Initializer *n);
static int init_empty(Initializer *n);
static void init_string(Initializer *n);
static int is_string_init(void);
static int is_char_array(Type *t);
static int is_wchar_array(Type *t);
static Type *parse_global_init(Obj *o, Type *ty, int unsized);
static Type *parse_global_init_body(Obj *o, Type *ty, int unsized);
static int in_global_init = 0; /* a compound literal here is a __cK global */
static int in_static_init = 0; /* C99 6.6p9: a static local's initializer: a
    compound literal is a new promoted object, its address not a constant (6.7.8p13) */
static int in_braced = 0; /* inside a '{' list, where a scalar may elide into
    the first member of a struct (C99 6.7.8p20); at the top level it may not */

/* the qualifiers of a parameter's first '[' ([const 3], [static 3]);
 * parse_declarator sets them, parse_params reads them (treated as int *const). */
static int dim0_q_const, dim0_q_vol;

/* when non-NULL, a function declarator's parameters go there (the reparse
 * of a definition) instead of a throwaway. */
Obj *func_params_target = NULL;

/* VLAs. While vla_ok (block scope, a parameter list, an abstract
 * declarator) a non-constant array size is accepted: its expression stays in
 * the type's vla_node and array_len is a placeholder 1. While a parameter
 * list is parsed, *vla_bound_params is the list built so far, so a later
 * parameter's bound may name an earlier one (970217-1). */
static int vla_ok;
Obj **vla_bound_params;

/* the `*` part of a declarator (pointer = { "*" { qualifier } }). */
static Type *parse_pointer_part(Type *base) {
    for (;;) {
        if (!(tok->len == 1 && tok->loc[0] == '*'))
            return base;
        advance();
        int q_const = 0, q_vol = 0; /* qualifiers after this '*' */
        for (;;) {
            if (tok_is(tok, "const"))
                q_const = 1;
            else if (tok_is(tok, "volatile"))
                q_vol = 1;
            else if (tok_is(tok, "restrict"))
                ; /* accepted after a '*', dropped */
            else
                break;
            advance();
        }
        base = pointer_to(base);
        if (q_const || q_vol)
            base = qualified(base, q_const, q_vol);
    }
}

/* a struct with a flexible array member, through any array of it. */
static int fam_type(Type *t) {
    while (t->kind == TY_ARRAY)
        t = t->base;
    return t->kind == TY_STRUCT && t->has_fam;
}

/* the suffixes of a direct declarator (suffix = "[" expression "]" or
 * "(" parameter-list ")"), read left to right and applied right to left on
 * top of base. The [ ]s keep the rules of the first stage: the first may be
 * empty (then, at the outermost level, the size comes from the initializer)
 * and may take qualifiers; a function suffix is applied last, and
 * one that makes a function return an array or a function is an error. */
/* does the array type t, at any depth, carry a VLA dimension? */
int has_vla_dim(Type *t) {
    while (t->kind == TY_ARRAY) {
        if (t->vla_node)
            return 1;
        t = t->base;
    }
    return 0;
}

static Type *parse_suffixes(Type *base, int unsized_ok, int *unsized) {
    int cap = 8; /* no fixed limit on the dimensions (C99 5.2.4.1 wants 12); grows */
    int *dims = xmalloc((size_t)cap * sizeof *dims);
    Node **dnode = xcalloc((size_t)cap, sizeof *dnode); /* the non-constant bounds */
    int ndims = 0;
    int saw_func = 0;
    for (;;) {
        if (tok->len == 1 && tok->loc[0] == '[') {
            if (saw_func)
                error_at(tok, "function returns an array");
            if (ndims == 0 && fam_type(base)) /* an array of a fam struct */
                error_at(tok, "invalid use of a struct with a flexible array member");
            advance();
            if (ndims == cap) {
                int old = cap; /* the realloc's new slots hold no value until written */
                cap *= 2;
                dims = realloc(dims, (size_t)cap * sizeof *dims);
                dnode = realloc(dnode, (size_t)cap * sizeof *dnode);
                memset(dnode + old, 0, (size_t)(cap - old) * sizeof *dnode);
            }
            if (ndims == 0) {
                dim0_q_const = dim0_q_vol = 0; /* [const 3], [static 3] */
                while (tok_is(tok, "const") || tok_is(tok, "volatile") ||
                       tok_is(tok, "restrict") || tok_is(tok, "static")) {
                    dim0_q_const |= tok_is(tok, "const");
                    dim0_q_vol |= tok_is(tok, "volatile");
                    advance();
                }
            }
            int len;
            if (tok->len == 1 && tok->loc[0] == ']') {
                if (ndims || !unsized_ok)
                    error_at(tok, "an array size must be a positive constant");
                len = 0; /* the size comes from the initializer */
            } else if (tok->len == 1 && tok->loc[0] == '*' && !ndims && unsized_ok) {
                advance();
                len = 0; /* C99 6.7.5.2: a [*] parameter is a pointer */
            } else {
                Node *sz = parse_cond(); /* a bound may be any expression */
                if (is_const(sz)) {
                    len = eval_const(sz);
                    if (len <= 0)
                        error_at(tok, "an array size must be a positive constant");
                } else if (vla_ok) {
                    len = 1; /* a placeholder: the size is computed when the declaration is reached */
                    dnode[ndims] = sz;
                } else {
                    error_at(tok, "a variable length array is not allowed here");
                }
            }
            dims[ndims++] = len;
            expect("]");
        } else if (tok->len == 1 && tok->loc[0] == '(') {
            /* an array: one already in base, or one the '['s pending here */
            if (base->kind == TY_ARRAY || ndims > 0)
                error_at(tok, ndims ? "array of functions" : "function returns an array");
            if (saw_func)
                error_at(tok, "function returns a function");
            saw_func = 1;
            /* a reparse for a definition collects the parameters in the
             * function itself; the first pass throws them away. */
            Obj dummy;
            Obj *fobj = func_params_target ? func_params_target : &dummy;
            if (!func_params_target)
                memset(&dummy, 0, sizeof dummy);
            int saved_vla = vla_ok;
            vla_ok = 1; /* a parameter's bound may be a VLA's */
            Obj **saved_params = vla_bound_params;
            vla_bound_params = &fobj->params; /* a later bound may name an earlier parameter */
            parse_params(fobj, base);
            vla_bound_params = saved_params;
            vla_ok = saved_vla;
            base = dummy.ty; /* a function type: nothing valid follows it */
            if (!func_params_target)
                obj_free(dummy.params); /* the prototype's params are thrown away, else they leak */
        } else
            break;
    }
    for (int i = ndims - 1; i >= 0; i--) {
        Type *t = array_of(base, dims[i] ? dims[i] : 1); /* the placeholder 1 */
        if (i == 0 && dims[i] == 0)
            t->unsized = 1; /* the size comes from the initializer */
        if (dnode[i])
            t->vla_node = dnode[i];
        base = t;
    }
    if (ndims && dims[0] == 0 && unsized_ok && unsized)
        *unsized = 1;
    free(dims);
    free(dnode);
    return base;
}

/* the direct declarator: the name, then the suffixes; or a "(" nested
 * declarator ")" and the suffixes, which apply to the type before the nested
 * declarator does. "(" starts a nested declarator when the next token is one
 * of "*" "(" "[" or an identifier that is not a typedef name (int ((x)) is
 * the name x); otherwise it starts a parameter list (int (int) is a
 * function type). */
Type *parse_declarator(Type *base, const char **name, Token **ntok, int *unsized,
                       int in_param);
static Type *parse_direct_declarator(Type *base, const char **name, Token **ntok,
                                     int *unsized, int in_param, int unsized_ok);

static Type *parse_direct_declarator(Type *base, const char **name, Token **ntok,
                                     int *unsized, int in_param, int unsized_ok) {
    int nested = tok->len == 1 && tok->loc[0] == '(' &&
        (tok->next->len == 1 &&
            (tok->next->loc[0] == '*' || tok->next->loc[0] == '(' || tok->next->loc[0] == '[') ?
            1 :
            tok->next->kind == TK_IDENT && !is_type_name(tok->next));
    if (nested) {
        Token *inner = tok->next; /* the first token of the nested declarator */
        advance(); /* "(" */
        int depth = 1;
        while (depth) { /* to just after the matching ')' */
            if (tok->kind == TK_EOF) /* no ')' to match (broken input) */
                error_at(tok, "unexpected end of file in declarator");
            if (tok->len == 1 && tok->loc[0] == '(')
                depth++;
            else if (tok->len == 1 && tok->loc[0] == ')')
                depth--;
            advance();
        }
        /* the suffixes after the ')' apply below the nested declarator, which
         * is read (in tokens) after them: parse the suffixes for the type,
         * remember where they end, read the inner declarator, and land there.
         * Those suffixes are part of the return type: their parameters (if a
         * function) are not parameters of the defined function. */
        Obj *saved_target = func_params_target;
        func_params_target = NULL;
        Type *t = parse_suffixes(base, unsized_ok, unsized);
        func_params_target = saved_target;
        Token *after = tok;
        tok = inner;
        nest_push(inner, "declarator");
        Type *r = parse_declarator(t, name, ntok, unsized, in_param);
        nest_depth--;
        tok = after;
        return r;
    }
    if (tok->kind == TK_IDENT) {
        *ntok = tok;
        *name = xstrndup(tok->loc, (size_t)tok->len);
        advance();
    } else {
        *name = xstrndup("", 0); /* an unnamed parameter or declarator */
        *ntok = tok;
    }
    return parse_suffixes(base, unsized_ok, unsized);
}

/* a declarator: the `*`s, the name (empty for an unnamed parameter), and
 * the suffixes. `[]` is a placeholder whose size the initializer gives
 * (*unsized). in_param: a parameter (the nested-declarator disambiguation). */
Type *parse_declarator(Type *base, const char **name, Token **ntok, int *unsized,
                       int in_param) {
    int stars = (tok->len == 1 && tok->loc[0] == '*');
    base = parse_pointer_part(base);
    Type *t = parse_direct_declarator(base, name, ntok, unsized, in_param, 1);
    if (!*name && !stars)
        *ntok = tok; /* an unnamed parameter: the token the declarator ended on */
    return t;
}

/* an abstract declarator: the declarator's type without the name, for a
 * type name (cast, sizeof) or an unnamed parameter. */
static Type *parse_abstract_declarator(Type *base) {
    base = parse_pointer_part(base);
    const char *name;
    Token *ntok;
    int saved_vla = vla_ok;
    vla_ok = 1; /* sizeof(int[n]) and the like may carry a VLA dimension */
    Type *t = parse_direct_declarator(base, &name, &ntok, NULL, 0, 1); /* a compound literal's (T[]){...} */
    vla_ok = saved_vla;
    return t;
}

/* When the type is complete: scalars and pointers always, a struct or union
 * when it is completed, an array when its base is and its size is known. */
/* A tag declared in the current scope only (tags are per-scope lists). */
static TagEnt *tag_here(const char *s, int len) {
    for (TagEnt *e = scope->tags; e; e = e->next)
        if (e->len == len && memcmp(e->name, s, (size_t)len) == 0)
            return e;
    return NULL;
}

int is_complete_ty(Type *t) { /* exported for main.c's end-of-unit check */
    if (t == ty_void)
        return 0;
    while (t->kind == TY_ARRAY) {
        if (t->unsized)
            return 0;
        t = t->base;
    }
    if (t->kind == TY_STRUCT || t->kind == TY_UNION)
        return t->is_complete;
    return 1;
}

/* A bare `struct S;` or `union S;`: declare S incomplete in the current
 * scope, even when S is declared (even fully) in an outer scope. */
static void declare_bare_struct_tag(void) {
    Type *t = ty_new();
    t->kind = spec_tag_kind == TAG_STRUCT ? TY_STRUCT : TY_UNION;
    t->tag = xstrndup(spec_tag, (size_t)spec_tag_len);
    declare_tag(spec_tag, spec_tag_len, spec_tag_kind, t, spec_tag_tok);
}

/* A struct or union specifier (the tok is the 'struct' or the 'union'):
 * the (optional) tag, then either a member list or nothing. With a list: the tag (when there is one) is
 * declared, incomplete, before the members are read, so a member may be a
 * pointer to the type, and a self member is an incomplete type; an
 * incomplete one in the current scope is completed, a complete one in it is
 * a redefinition. The members are laid out in the order they are read:
 * a struct member at the smallest multiple of its size at or after the
 * offset, a union member at 0; a struct's size is rounded up to a multiple
 * of the greatest member alignment, a union's is the greatest member's size
 * (rounded up to its alignment). */
static Type *parse_struct_spec(int is_union) {
    advance(); /* the 'struct' or the 'union' */
    attr_packed_ok = 1; /* packed after the keyword is for a definition */
    int req = parse_attrs(); /* an aligned after the keyword, for the type */
    int reqval = attrs_align_val; /* saved; members clobber attrs_align_val */
    attr_packed_ok = 0;
    /* packed here is accepted only on a definition — before
     * the tag or before the '{' — and kept for the layout check at completion;
     * on a variable or a bare tag reference it is refused */
    Token *pk1 = attr_packed_tok;
    if (pk1) {
        Token *p = tok;
        if (p->kind == TK_IDENT && p->next)
            p = p->next;
        if (!(p->len == 1 && p->loc[0] == '{'))
            error_at(pk1, "attribute 'packed' is not supported");
        attr_packed_tok = NULL; /* a nested spec must not see it */
    }
    const char *kn = is_union ? "union" : "struct";
    TagKind kkind = is_union ? TAG_UNION : TAG_STRUCT;
    const char *tag = NULL;
    int taglen = 0;
    Token *tagtok = NULL;
    if (tok->kind == TK_IDENT) {
        tagtok = tok;
        tag = xstrndup(tok->loc, (size_t)tok->len);
        taglen = tok->len;
        advance();
    }
    if (!(tok->len == 1 && tok->loc[0] == '{')) {
        if (!tag)
            return NULL; /* a bare 'struct' or 'union' */
        TagEnt *te = lookup_tag(tag, taglen);
        if (te) {
            if (te->kind != kkind)
                error_at(tagtok, "'%s' is not a %s", tag, kn);
            spec_tag = tag;
            spec_tag_len = taglen;
            spec_tag_kind = kkind;
            spec_tag_tok = tagtok;
            spec_tag_outer = !tag_here(tag, taglen); /* found outside this scope */
            if (req > te->ty->align) { /* the aligned request joins the type */
                te->ty->align = req;
                if (te->ty->is_complete)
                    te->ty->size = (te->ty->size + req - 1) / req * req;
            }
            return te->ty;
        }
        Type *t = ty_new(); /* a forward reference */
        t->kind = is_union ? TY_UNION : TY_STRUCT;
        t->tag = tag;
        if (req > t->align)
            t->align = req; /* kept for the completion */
        declare_tag(tag, taglen, kkind, t, tagtok);
        return t;
    }
    /* a member list */
    Type *t;
    if (tag) {
        TagEnt *te = lookup_tag(tag, taglen);
        if (te) {
            if (te->kind != kkind)
                error_at(tagtok, "'%s' is not a %s", tag, kn);
            if (te->ty->is_complete && tag_here(tag, taglen))
                error_at(tagtok, "redefinition of '%s %s'", kn, tag);
            if (te->ty->is_complete) {
                /* complete in an outer scope: a new tag in the current one (C99 6.7.2.3) */
                t = ty_new();
                t->kind = is_union ? TY_UNION : TY_STRUCT;
                t->tag = tag;
                declare_tag(tag, taglen, kkind, t, tagtok);
            } else
                t = te->ty; /* an incomplete one: complete it */
        } else {
            t = ty_new();
            t->kind = is_union ? TY_UNION : TY_STRUCT;
            t->tag = tag; /* declared, incomplete, before the members are read */
            declare_tag(tag, taglen, kkind, t, tagtok);
        }
    } else {
        t = ty_new(); /* untagged: a new type, each time */
        t->kind = is_union ? TY_UNION : TY_STRUCT;
    }
    Token *ob = tok;
    advance(); /* the '{' */
    nest_push(ob, "struct definition"); /* a nested struct definition recurses here */
    int hasbf = 0; /* a bit-field anywhere refuses `packed` */
    long long bp = 0; /* a bit position from the start (0 for each union member) */
    long long usize = 0; /* a union: the largest (bp + 7) / 8 reached */
    int count = 0;
    int fam = 0; /* the member just read was a flexible array (';' taken) */
    for (;;){
        if (tok->len == 1 && tok->loc[0] == '}') {
            if (count == 0)
                error_at(tok, "empty struct or union");
            break;
        }
        Type *base = parse_declspec(NULL, NULL); /* no storage class, no typedef */
        for (;;) {
            const char *name;
            Token *ntok;
            int unsized = 0;
            Type *mty = parse_declarator(base, &name, &ntok, &unsized, 0);
            if (mty->kind == TY_FUNC)
                error_at(ntok, "function type"); /* C99 6.7.2.1p3: a member */
            int al = spec_attr_align; /* an aligned among the specifiers */
            int aval = spec_attr_align_val;
            spec_attr_align = 0;
            spec_attr_align_val = 0;
            int a2 = parse_attrs(); /* one after the member's declarator */
            al_conflict(al, a2, aval);
            if (a2 > al)
                al = a2;
            if (al > mty->align)
                mty = ty_aligned_to(mty, al);
            /* a bit-field declarator `name : width` (or `: width`) */
            int bf = tok->kind == TK_PUNCT && tok->len == 1 && tok->loc[0] == ':';
            int bf_w = 0;
            if (bf)
                hasbf = 1;
            if (bf) {
                advance(); /* the ':' */
                Node *we = parse_cond();
                if (!is_integer(mty))
                    error_at(ntok, "bit-field '%s' has an invalid type", name);
                if (!is_const(we))
                    error_at(we->tok, "bit-field width is not constant");
                bf_w = eval_const(we);
                if (bf_w < 0)
                    error_at(we->tok, "negative width in bit-field '%s'", name);
                int bits = mty == ty_bool ? 1 : mty->size * 8; /* _Bool has 1 bit */
                if (bf_w > bits)
                    error_at(we->tok, "width of '%s' exceeds its type", name);
                if (bf_w == 0 && name[0])
                    error_at(we->tok, "zero width for bit-field '%s'", name);
            }
            if (name[0]) {
                for (Member *m = t->members; m; m = m->next)
                    if (!strcmp(m->name, name))
                        error_at(ntok, "duplicate member '%s'", name);
            }
            if (unsized) { /* a flexible array member, `T name[]`, at the end */
                if (is_union)
                    error_at(ntok, "flexible array member in union");
                int semi = 0;
                if (tok->len == 1 && tok->loc[0] == ',')
                    error_at(ntok, "flexible array member not at end of struct");
                if (tok->len == 1 && tok->loc[0] == ';') {
                    advance(); /* the ';' */
                    semi = 1;
                }
                if (!(tok->len == 1 && tok->loc[0] == '}'))
                    error_at(ntok, "flexible array member not at end of struct");
                if (!t->members)
                    error_at(ntok, "flexible array member in otherwise empty struct");
                if (!is_complete_ty(mty->base))
                    error_at(ntok, "member '%s' has incomplete type", name);
                Member *fm = xcalloc(1, sizeof *fm);
                fm->name = name;
                fm->ty = mty;
                fm->tok = ntok;
                fm->is_flex = 1;
                fm->align_req = al;
                bp = (bp + 8LL * mty->align - 1) / (8LL * mty->align) * 8LL * mty->align;
                fm->offset = bp / 8; /* the cursor; nothing is added to the size */
                if (mty->align > t->align)
                    t->align = mty->align;
                t->has_fam = 1;
                fm->next = t->members;
                t->members = fm; /* the list is reversed; the order is by offset */
                count++;
                fam = semi; /* its ';' was taken; the loop's expect(";") skips */
                break;
            }
            if (!is_union && fam_type(mty)) /* a fam struct as a member */
                error_at(ntok, "invalid use of a struct with a flexible array member");
            if (!is_complete_ty(mty))
                error_at(ntok, "member '%s' has incomplete type", name);
            /* an unnamed bit-field is not a member (no name to use) */
            Member *m = NULL;
            if (!bf || (name[0] && bf_w > 0)) {
                m = xcalloc(1, sizeof *m);
                m->name = name;
                m->ty = mty;
                m->tok = ntok;
                m->align_req = al;
            }
            long long A = mty->size; /* a bit-field's storage unit is its declared type */
            if (is_union) {
                bp = 0; /* a union member always starts at bit 0 */
            }
            if (bf_w > 0) { /* a bit-field of width W > 0 */
                /* gcc -m32's rule, probed with sizeof/offsetof and byte
                 * dumps. A field of an int-sized type (char, short, int: unit
                 * 1, 2 or 4 bytes) does not straddle a boundary of its unit's
                 * size: bp is rounded up to it when the field would cross one
                 * ({short:12; short:12} puts the second field at bit 16).
                 * A long long field (8 bytes, wider than the 4-byte word)
                 * A long long field (wider than the 4-byte word) packs bit by
                 * bit but must fit in a 64-bit window that starts at a 32-bit
                 * boundary: a field that would cross the window's end jumps to
                 * the next window ({uint:7; long long:60} sits at bit 32, not
                 * 7; {char:7; long long:57} stays at 7; {ll:3; ll:62} at 32).
                 * A named field raises the struct's alignment to the type's
                 * alignment, not its size: long long is aligned to 4 on i386
                 * (a named one leaves {unsigned long long:3} a 4-byte struct),
                 * an unnamed one does not. */
                if (A <= 4) {
                    if (bp / (8LL * A) != (bp + bf_w - 1) / (8LL * A))
                        bp = (bp + 8LL * A - 1) / (8LL * A) * 8LL * A;
                } else if (bp + bf_w > bp / 32 * 32 + 64) {
                    bp = bp / 32 * 32 + 32;
                }
                if (m) {
                    /* the member's unit starts at an aligned boundary —
                     * its own size for an int type, a 32-bit window for long
                     * long — so the unit's load/store is aligned (the emulator
                     * faults on an unaligned one) though the field itself sits
                     * at an odd bit; the field's bits stay at bp overall. */
                    long long U = A <= 4 ? 8LL * A : 32;
                    m->offset = (bp / U) * (U / 8);
                    m->bit_offset = bp - 8 * m->offset;
                    m->bit_width = bf_w;
                }
                bp += bf_w;
                if (name[0] && mty->align > t->align)
                    t->align = mty->align;
            } else if (bf) { /* an unnamed bit-field of width 0: just round up */
                bp = (bp + 8LL * mty->align - 1) / (8LL * mty->align) * 8LL * mty->align;
            } else { /* an ordinary member */
                bp = (bp + 8LL * mty->align - 1) / (8LL * mty->align) * 8LL * mty->align;
                if (m)
                    m->offset = bp / 8;
                bp += 8LL * mty->size;
                if (mty->align > t->align)
                    t->align = mty->align;
            }
            if (m) {
                m->next = t->members;
                t->members = m; /* the list is reversed; the order is by offset */
            }
            if (is_union && (bp + 7) / 8 > usize)
                usize = (bp + 7) / 8;
            count++; /* an unnamed bit-field still makes the struct non-empty */
            if (tok->len == 1 && tok->loc[0] == ',') {
                advance();
                continue;
            }
            break;
        }
        if (!fam)
            expect(";"); /* it consumes the ';' */
    }
    expect("}");
    nest_depth--;
    if (is_union) {
        t->size = (usize + t->align - 1) / t->align * t->align;
    } else {
        t->size = ((bp + 7) / 8 + t->align - 1) / t->align * t->align;
    }
    attr_packed_ok = 1; /* packed after the '}' is for this definition */
    int al2 = parse_attrs(); /* an aligned after the '}' joins the type */
    attr_packed_ok = 0;
    if (req && al2 && reqval != attrs_align_val)
        error_at(tok, "conflicting 'aligned' attributes");
    if (al2 > req)
        req = al2;
    if (req > t->align)
        t->align = req;
    t->size = (t->size + t->align - 1) / t->align * t->align;
    /* the members were collected head-first; reverse them into the type's
     * (declaration, offset) order, which the initializers and readers use */
    Member *rev = NULL, *m = t->members, *next;
    while (m) {
        next = m->next;
        m->next = rev;
        rev = m;
        m = next;
    }
    /* `packed` is checked against gcc's whole layout.
     * gcc gives the type a second alignment (galign): 1 for a packed type
     * unless `aligned' raises it, else the greatest member galign. Place
     * every member twice — at the natural alignment and at gcc's — and
     * refuse when any offset or the size differs: packed changes nothing.
     * A packed type with a bit-field is refused as before. The check
     * runs at every completion; a difference can only come from a packed
     * type, so the message is right wherever it fires. */
    Token *pk = attr_packed_tok ? attr_packed_tok : pk1;
    if (pk && hasbf)
        error_at(pk, "attribute 'packed' is not supported");
    int gp = pk != NULL;
    int ga = 0;
    long long cur_g = 0, big_g = 0;
    int diff = 0;
    for (Member *q = rev; q; q = q->next) {
        int pa = gp ? (q->align_req > 1 ? q->align_req : 1)
                    : (ty_galign(q->ty) > q->align_req ? ty_galign(q->ty) : q->align_req);
        if (pa > ga)
            ga = pa;
        if (q->bit_width)
            continue; /* bit-fields: refused with packed above */
        long long off_g = is_union ? 0 : (cur_g + pa - 1) / pa * pa;
        if (q->offset != (int)off_g && !hasbf)
            diff = 1; /* bit-fields: b32's own placement, not compared */
        if (q->is_flex)
            continue; /* a flexible member: nothing is added to the size */
        cur_g = off_g + q->ty->size;
        if (q->ty->size > big_g)
            big_g = q->ty->size;
    }
    if (req > ga)
        ga = req;
    if (ga < 1)
        ga = 1; /* an empty type: gcc's alignment is 1 */
    t->galign = ga;
    long long size_g = is_union ? big_g : cur_g;
    size_g = (size_g + ga - 1) / ga * ga;
    if (!hasbf && (diff || size_g != (long long)t->size))
        error_at(pk ? pk : tok, "attribute 'packed' is not supported");
    /* C11 6.7.2.1p13: an unnamed struct or union member's members
     * are spliced into this type, at their offsets within it, as if declared
     * here; a name then collides with an outer one (gcc's duplicate error). */
    Member **pp = &rev;
    while (*pp) {
        Member *m = *pp;
        if (!m->name[0] && !m->bit_width &&
            (m->ty->kind == TY_STRUCT || m->ty->kind == TY_UNION) && m->ty->members) {
            Member *inner = NULL, *last = NULL; /* copies: the inner type keeps its own list */
            for (Member *q = m->ty->members; q; q = q->next) {
                Member *c = xcalloc(1, sizeof *c);
                *c = *q;
                c->name = xstrndup(q->name, strlen(q->name)); /* the copy owns its name */
                c->offset += m->offset;
                c->next = NULL;
                if (last)
                    last->next = c;
                else
                    inner = c;
                last = c;
            }
            last->next = m->next; /* the copies take the slot, in order */
            *pp = inner;
            pp = &last->next;
            continue;
        }
        pp = &m->next;
    }
    /* a spliced name collides with any other one (gcc's duplicate error) */
    for (Member *a = rev; a; a = a->next)
        if (a->name[0])
            for (Member *b = a->next; b; b = b->next)
                if (b->name[0] && !strcmp(a->name, b->name))
                    error_at(b->tok, "duplicate member '%s'", a->name);
    t->members = rev;
    attr_packed_tok = NULL;
    t->is_complete = 1;
    type_refresh_qualified(t); /* qualified copies cached while incomplete */
    return t;
}

/* A type-name: a declspec and the abstract declarator (after sizeof's '('). */
Type *parse_type_name(void) { return parse_abstract_declarator(parse_declspec(NULL, NULL)); }

/* The object named s from the file scope only (the outermost scope): a
 * `static` or `extern` in a block always refers to the file-scope object, not
 * to a local of an outer block. */
static Obj *file_lookup(const char *s, int len) {
    Scope *fs = scope;
    while (fs->outer)
        fs = fs->outer;
    for (NameEnt *ent = fs->first; ent; ent = ent->next) {
        const char *n = ent->obj->name;
        if (n && (int)strlen(n) == len && !strncmp(n, s, (size_t)len))
            return ent->obj;
    }
    return NULL;
}

/* Add o's name to the file scope (the outermost): a `static` or `extern` in a
 * block names the file-scope object, not one of the block scopes. */
static void declare_in_file(Obj *o) {
    Scope *fs = scope;
    while (fs->outer)
        fs = fs->outer;
    NameEnt *e = xcalloc(1, sizeof *e);
    e->obj = o;
    NameEnt **tail = &fs->first;
    while (*tail)
        tail = &(*tail)->next;
    *tail = e;
}

/* A declaration in a compound statement: a list of init-declarators and a ';'.
 * Returns the chain of ND_INIT statements, one per declarator. */
Node *parse_declaration(void) {
    int sclass = SC_NONE;
    Type *base = parse_declspec(&sclass, NULL);
    if (tok->len == 1 && tok->loc[0] == ';') {
        if (spec_tag && spec_tag_outer) /* a bare `struct S;` (tag rule 3) */
            declare_bare_struct_tag();
        advance(); /* a declaration without a declarator */
        return NULL;
    }
    if (sclass == SC_TYPEDEF) {
        /* the names only: each stands for its declarator's type, scope only.
         * a VLA typedef also gets a statement: its size is evaluated each
         * time the declaration is reached (C99 6.7.7p3), into a hidden slot. */
        int saved_vla = vla_ok;
        vla_ok = 1; /* a typedef may name a VLA type (C99 6.7.5.2) */
        Node *head = NULL, **tail = &head;
        for (;;) {
            const char *name;
            Token *ntok;
            int unsized = 0;
            Type *ty = parse_declarator(base, &name, &ntok, &unsized, 0);
            (void)unsized;
            int al = spec_attr_align;
            int aval = spec_attr_align_val;
            spec_attr_align = 0;
            spec_attr_align_val = 0;
            int a2 = parse_attrs();
            al_conflict(al, a2, aval);
            if (a2 > al)
                al = a2;
            if (al)
                ty = ty_aligned_to(ty, al); /* a new type with that alignment */
            if (tok->len == 1 && tok->loc[0] == '=')
                error_at(tok, "typedef '%s' is initialized", name);
            Obj *o = xcalloc(1, sizeof *o);
            o->name = name;
            o->tok = ntok;
            o->ty = ty;
            o->is_typedef = 1;
            declare_name(o);
            if (has_vla_dim(ty)) { /* save the size at the declaration */
                ty->vla_saved = o;
                Node *st = xcalloc(1, sizeof *st);
                st->kind = ND_INIT;
                st->var = o;
                st->tok = ntok;
                *tail = st;
                tail = &st->next;
            }
            if (!(tok->len == 1 && tok->loc[0] == ','))
                break;
            advance();
        }
        vla_ok = saved_vla;
        expect(";");
        return head; /* NULL without a VLA typedef: a declaration is not a statement */
    }
    Node *head = NULL, **tail = &head;
    for (;;) {
        const char *name;
        Token *ntok;
        int unsized = 0;
        int saved_vla = vla_ok;
        vla_ok = 1; /* block scope: a VLA is allowed (C99 6.7.5.2) */
        Type *ty = parse_declarator(base, &name, &ntok, &unsized, 0);
        vla_ok = saved_vla;
        int al = spec_attr_align; /* an aligned among the specifiers or after */
        int aval = spec_attr_align_val;
        spec_attr_align = 0;
        spec_attr_align_val = 0;
        int a2 = parse_attrs();
        al_conflict(al, a2, aval);
        if (a2 > al)
            al = a2;
        if (al && ty->kind != TY_FUNC)
            ty = ty_aligned_to(ty, al);
        if (has_vla_dim(ty) && (sclass == SC_STATIC || sclass == SC_EXTERN))
            error_at(ntok, "a variable length array cannot be static or extern");
        if (ty->kind == TY_FUNC) {
            /* a function declaration in a block (C99 6.7p3), e.g. a header
             * in an #include: file-scope objects, not a statement; the list may
             * mix functions and other declarators (C99 6.7p3) */
            if (sclass != SC_NONE && sclass != SC_EXTERN) /* a block-scope
                function declaration takes no storage class but extern (C99 6.7.1p3) */
                error_at(ntok, "invalid storage class for function '%s'", name);
            parse_func_one(name, ntok, ty, sclass, 0, base);
            if (!(tok->len == 1 && tok->loc[0] == ','))
                break;
            advance();
            continue;
        }
        if (ty->kind == TY_VOID && name[0])
            error_at(ntok, "variable of type void");
        /* C99 6.7p7: an extern declaration in a block may have an
         * incomplete type; a definition here needs it complete */
        if (!is_complete_ty(ty) && !unsized && !(base->kind == TY_ARRAY && base->unsized) &&
            sclass != SC_EXTERN)
            error_at(ntok, "variable '%s' has incomplete type", name);
        /* an array's element type is complete when the array is
         * declared, extern or not */
        if (ty->kind == TY_ARRAY && !is_complete_ty(ty->base))
            error_at(ntok, "array type has incomplete element type");
        if (sclass == SC_EXTERN) {
            /* the file-scope object, found or created as a pure `extern`; the name
             * goes to this block only. */
            Obj *fo = file_lookup(name, (int)strlen(name)); /* ntok is not the name token when the declarator is unnamed */
            if (!fo) {
                fo = xcalloc(1, sizeof *fo);
                fo->name = name;
                fo->tok = ntok;
                fo->is_local = 0;
                fo->is_extern = 1;
                fo->ty = ty;
                declare_in_file(fo);
                *prog_tail = fo;
                prog_tail = &fo->next;
            }
            if (tok->len == 1 && tok->loc[0] == '=')
                error_at(ntok, "'extern' variable '%s' has an initializer", name);
            declare_name(fo); /* a duplicate in this block is an error */
            if (tok->len == 1 && tok->loc[0] == ',') {
                advance();
                continue;
            }
            break;
        }
        if (sclass == SC_STATIC) {
            /* a definition with internal linkage: a file-scope global __l<counter>_name;
             * the block keeps a lookup-only copy. A file-wide counter names them
             * uniquely (same name in different functions or sibling blocks wouldn't clash). */
            static int static_counter = 0;
            char gname[128];
            snprintf(gname, sizeof gname, "__l%d_%.*s", static_counter++, (int)strlen(name), name);
            Obj *gobj = xcalloc(1, sizeof *gobj);
            gobj->name = xstrndup(gname, strlen(gname));
            gobj->tok = ntok;
            gobj->is_local = 0;
            gobj->is_static = 1;
            gobj->is_definition = 1;
            gobj->ty = ty;
            if (tok->len == 1 && tok->loc[0] == '=') {
                advance();
                if (ty->kind == TY_ARRAY && ty->unsized)
                    unsized = 1;
                in_static_init = 1; /* C99 6.6p9: a compound literal's promoted
                    object is not an address constant for a static's initializer */
                gobj->ty = parse_global_init(gobj, ty, unsized);
                in_static_init = 0;
            }
            declare_in_file(gobj);
            *prog_tail = gobj;
            prog_tail = &gobj->next;
            Obj *stub = xcalloc(1, sizeof *stub);
            stub->name = name;
            stub->tok = ntok;
            stub->is_local = 0;
            stub->ty = gobj->ty;
            stub->storage = gobj;
            declare_name(stub);
            if (tok->len == 1 && tok->loc[0] == ',') {
                advance();
                continue;
            }
            break;
        }
        Obj *o = xcalloc(1, sizeof *o);
        o->name = name;
        o->tok = ntok;
        o->is_local = 1;
        o->is_register = sclass == SC_REGISTER; /* auto changes nothing; step 4 checks & */
        o->ty = ty; /* before declare(): the initializer may use the name
                     * (C99 6.7p23, e.g. `sizeof *o` in `Obj *o = f(sizeof *o)`) */
        declare(o);
        if (has_vla_dim(ty) && (tok->len == 1 && tok->loc[0] == '='))
            error_at(ntok, "a variable length array cannot be initialized"); /* C99 6.7.9p22 */
        Node *init = xcalloc(1, sizeof *init);
        init->kind = ND_INIT;
        init->tok = ntok;
        init->var = o;
        if (unsized && !(tok->len == 1 && tok->loc[0] == '='))
            error_at(ntok, "array size missing");
        if (tok->len == 1 && tok->loc[0] == '=') {
            advance();
            if (ty->kind == TY_ARRAY) { /* the array goes through the tree */
                Initializer *in = init_new(ty, ntok);
                if (tok->len == 1 && tok->loc[0] == '{')
                    init_braced(in);
                else if ((is_char_array(ty) || is_wchar_array(ty)) && is_string_init())
                    init_string(in);
                else
                    error_at(tok, "an array initializer needs '{'");
                if (ty->unsized) { /* a [] sized by the initializer */
                    if (in->nchildren == 0)
                        error_at(ntok, "array size missing");
                    ty = in->ty = array_of(ty->base, in->nchildren);
                } else if (init_empty(in))
                    error_at(ntok, "empty initializer");
                init->init_tree = in;
            } else if (is_scalar(ty)) { /* the scalar goes through the tree */
                init->init_tree = init_new(ty, ntok);
                init_any(init->init_tree);
                if (is_pointer(ty))
                    check_assignable(ty, init->init_tree->expr, init->init_tree->expr->tok,
                                     "an initializer");
            } else { /* a struct or union through the tree */
                init->init_tree = init_new(ty, ntok);
                init_any(init->init_tree);
            }
        }
        o->ty = ty;
        *tail = init;
        tail = &init->next;
        if (!(tok->len == 1 && tok->loc[0] == ','))
            break;
        advance();
    }
    expect(";");
    return head;
}

/* The parameter list of a function: (void), (), or a list of int parameters
 * (unnamed ones allowed). The parameters go into f->params; f->ty becomes the
 * function's type. In a definition the named parameters are also declared in
 * the body's scope, by the caller. */
void parse_params(Obj *f, Type *ret) {
    expect("(");
    Type **ptys = NULL;
    int nptys = 0;
    int is_oldstyle = 0; /* an empty '()' (unprototyped) */
    int is_variadic = 0; /* ends with ', ...' */
    /* (void): the parameter list is empty; a 'void' followed by anything
     * else is a void * parameter */
    if (tok_is(tok, "void") && tok->next && tok->next->len == 1 && tok->next->loc[0] == ')')
        advance();
    else if (tok->len == 1 && tok->loc[0] == ')')
        is_oldstyle = 1; /* int f(); - the arguments are not checked */
    else {
        for (;;) {
            if (tok_is(tok, "..."))
                error_at(tok, "ISO C requires a named argument before '...'");
            if (tok->kind == TK_IDENT && !is_type_name(tok)) {
                /* the names of a K&R definition's header (C99 6.9.1):
                 * the declaration list after the ')' gives their types.
                 * The function has no prototype, so skip the whole name
                 * list and treat it as unprototyped. */
                is_oldstyle = 1;
                int depth = 1;
                while (depth > 0 && !tok_is(tok, ")")) {
                    if (tok->kind == TK_EOF) /* no ')' to match (broken input) */
                        error_at(tok, "unexpected end of file in parameter list");
                    if (tok->len == 1 && tok->loc[0] == '(')
                        depth++;
                    else if (tok->len == 1 && tok->loc[0] == ')')
                        depth--;
                    advance();
                }
                break;
            }
            Token *stok = tok; /* where the (forbidden) storage class would be */
            int psc = SC_NONE;
            Type *base = parse_declspec(&psc, NULL);
            if (psc != SC_NONE && psc != SC_REGISTER)
                error_at(stok, "storage class not allowed here"); /* register is the only one allowed */
            const char *name;
            Token *ntok;
            int unsized = 0; /* '[]' as a parameter: no size needed (a pointer) */
            /* a function suffix in a parameter's type is not the defined
             * function's own list: it goes to the throwaway dummy. */
            Obj *saved_target = func_params_target;
            func_params_target = NULL;
            Type *pty = parse_declarator(base, &name, &ntok, &unsized, 1);
            func_params_target = saved_target;
            spec_attr_align = 0; /* a parameter's own aligned is ignored */
            parse_attrs();
            if (pty->kind == TY_VOID && name[0])
                error_at(ntok, "variable of type void");
            Node *vla_bound = NULL; /* the outer dimension's bound, run at entry */
            if (pty->kind == TY_ARRAY) {
                vla_bound = pty->vla_node;
                pty = pointer_to(pty->base); /* an array parameter is a pointer */
                if (dim0_q_const || dim0_q_vol) /* [const 3] is int *const a */
                    pty = qualified(pty, dim0_q_const, dim0_q_vol);
                dim0_q_const = dim0_q_vol = 0;
            }
            if (pty->kind == TY_FUNC) /* C99 6.7.5.3p8: a function parameter is a pointer */
                pty = pointer_to(pty);
            Obj *p = xcalloc(1, sizeof *p);
            p->ty = pty;
            p->tok = ntok;
            p->name = name;
            p->is_local = 1;
            p->is_register = psc == SC_REGISTER;
            p->is_byref = pty->kind == TY_STRUCT || pty->kind == TY_UNION;
            p->vla_bound = vla_bound;
            Obj **ptail = &f->params;
            while (*ptail)
                ptail = &(*ptail)->next;
            *ptail = p;
            ptys = realloc(ptys, (size_t)(nptys + 1) * sizeof *ptys);
            if (!ptys)
                fatal("out of memory");
            /* the function's type drops each parameter's top-level
             * qualifiers (C99 6.7.5.3p15); the body keeps them (p->ty). */
            ptys[nptys++] = unqualified(pty);
            if (!(tok->len == 1 && tok->loc[0] == ','))
                break;
            advance();
            if (tok_is(tok, "...")) { /* ', ...' after at least one named parameter */
                is_variadic = 1;
                advance();
                break;
            }
        }
    }
    expect(")");
    /* the function's type drops the return type's top-level qualifiers. */
    f->ty = func_type(unqualified(ret), ptys, nptys, is_oldstyle, is_variadic);
}


/* Add o's name to the current scope only (a duplicate is an error): the
 * scope-only path, for parameters (already in the locals list), typedefs, and
 * enum constants. the duplicate check uses the scope's hash when it has
 * one, and the append is through the scope's tail pointer. */
void declare_name(Obj *o) {
    if (name_find(scope, o->name))
        error_at(o->tok, "redeclaration of '%s'", o->name);
    NameEnt *ne = xcalloc(1, sizeof *ne);
    ne->obj = o;
    *scope->tail = ne;
    scope->tail = &ne->next;
    name_hash_enter(scope, ne);
}

/* Add o's name to the file scope (a duplicate is checked by the caller,
 * where the old object is known). */
void declare_file(Obj *o) {
    NameEnt *e = xcalloc(1, sizeof *e);
    e->obj = o;
    *scope->tail = e;
    scope->tail = &e->next;
    name_hash_enter(scope, e);
}

/* The size of the scalar type at the bottom of t (an array's elements, down to
 * the last [N]): an int array is 4, a char array is 1, and so on. */
static int scalar_size(Type *t) {
    while (t->kind == TY_ARRAY)
        t = t->base;
    return is_scalar(t) ? t->size : 4;
}

/* ---- the initializer tree ---- */

static Initializer *init_new(Type *ty, Token *t);
static void init_clear(Initializer *n);
static void init_any(Initializer *n);
static void init_braced(Initializer *n);
static void init_braced_body(Initializer *n);
static void init_elided(Initializer *n, int from, int after_value);
static void init_string(Initializer *n);
static void init_grow(Initializer *n);
static int is_char_array(Type *t);
static void global_init_bytes(Initializer *n, uint8_t *buf, Obj *o, int off, Member *m);

/* An array of character: its elements are char or unsigned char (a string
 * literal initializes it; a two-dimensional char array is a list of strings). */
static int is_char_array(Type *t) {
    if (t->kind != TY_ARRAY)
        return 0;
    Type *b = unqualified(t->base); /* the element may be qualified */
    return b->kind != TY_ARRAY && (b == ty_char || b == ty_uchar);
}

/* a wide string literal initializes an array of long (wchar_t). */
static int is_wchar_array(Type *t) {
    if (t->kind != TY_ARRAY)
        return 0;
    Type *b = unqualified(t->base);
    return b->kind != TY_ARRAY && b == ty_long;
}

/* An array of unknown size: a child for one more element. */
static void init_grow(Initializer *n) {
    n->children = realloc(n->children, (size_t)(n->nchildren + 1) * sizeof *n->children);
    if (!n->children)
        fatal("out of memory");
    n->children[n->nchildren] = init_new(n->ty->base, n->tok);
    n->nchildren++;
}

/* A new node, empty, with a child for every member of a struct or union; an
 * array's elements (any size) grow as they are reached: only the initializers
 * given get a node (a 3-million element array made one node per
 * element). The members' children are in the type's order (offsets), as the
 * members' list is. */
static Initializer *init_new(Type *ty, Token *t) {
    Initializer *n = xcalloc(1, sizeof *n);
    n->ty = ty;
    n->tok = t;
    n->active = -1;
    if (ty->kind == TY_STRUCT || ty->kind == TY_UNION) {
        /* named members only (an unnamed bit-field and a flexible array have
         * no child), in order */
        int i = 0;
        for (Member *m = ty->members; m; m = m->next)
            if (!m->is_flex)
                i++;
        if (i) {
            n->children = xcalloc((size_t)i, sizeof *n->children);
            i = 0;
            for (Member *m = ty->members; m; m = m->next)
                if (!m->is_flex)
                    n->children[i++] = init_new(m->ty, t);
        }
        n->nchildren = i;
    }
    return n;
}

/* A subobject named twice: clear it, every child empty, expr NULL, active -1. */
static void init_clear(Initializer *n) {
    n->expr = NULL;
    n->has_val = 0; /* a folded value goes with it */
    n->active = -1;
    for (int i = 0; i < n->nchildren; i++)
        init_clear(n->children[i]);
}

/* Brace elision: the items of n's list without braces, from position `from` to
 * its last element or member. When after_value is 0 (called from init_any), the
 * first item is read at once; every later item, and the first when after_value
 * is 1, is read only if the next token is `,` and the one after is neither `}`
 * nor a designator (`[` or `.`): then the `,` is taken and the item read with
 * init_any. Otherwise, or when the position passes the last child, it stops,
 * leaving the `,` (or `}`) to the caller. */
static void init_elided(Initializer *n, int from, int after_value) {
    int pos = from;
    int first = 1;
    while (n->ty->kind == TY_ARRAY ? (n->ty->unsized || pos < n->ty->array_len)
                                   : pos < n->nchildren) {
        if (!(first && after_value == 0)) {
            if (!(tok->len == 1 && tok->loc[0] == ','))
                return;
            if (tok->next && tok->next->len == 1 && (tok->next->loc[0] == '}' ||
                                                     tok->next->loc[0] == '[' ||
                                                     tok->next->loc[0] == '.'))
                return;
            advance(); /* the ',' */
        }
        first = 0;
        if (n->ty->kind == TY_ARRAY)
            init_grow(n);
        init_any(n->children[pos]);
        pos++;
    }
}

/* A string literal is the whole initializer of a char array when the first
 * token after the TK_STRs in a row is ',', '}' or ';': "abc"[i] is an
 * expression, not an initializer (C99 6.7.8p14). */
static int is_string_init(void) {
    if (tok->kind != TK_STR)
        return 0;
    Token *t = tok;
    while (t->next && t->next->kind == TK_STR)
        t = t->next;
    Token *after = t->next;
    return tok_is(after, ",") || (after->len == 1 && (after->loc[0] == '}' || after->loc[0] == ';'));
}

static void init_string(Initializer *n) {
    int m = 0;
    int wide = 0;
    for (Token *t = tok; t->kind == TK_STR; t = t->next) {
        m += t->str_len;
        wide = wide || t->wide;
    }
    Token *first = tok;
    uint8_t *buf = xcalloc(1, wide ? (size_t)(m + 1) * 4 : (size_t)m + 1);
    int i = 0;
    for (;;) {
        if (wide) {
            uint32_t *w = (uint32_t *)buf;
            if (tok->wide)
                for (int k = 0; k < tok->str_len; k++)
                    w[i + k] = tok->wstr[k];
            else
                for (int k = 0; k < tok->str_len; k++)
                    w[i + k] = (uint8_t)tok->str[k];
        } else {
            memcpy(buf + i, tok->str, (size_t)tok->str_len);
        }
        i += tok->str_len;
        advance();
        if (tok->kind != TK_STR)
            break;
    }
    /* unqualified: `const wchar_t ws[]` has a const-qualified base. */
    if ((unqualified(n->ty->base) == ty_long) != wide)
        error_at(first, "a wide string literal needs a long array, and vice versa");
    if (n->ty->unsized) {
        n->ty = array_of(n->ty->base, m + 1);
        n->children = xcalloc((size_t)(m + 1), sizeof *n->children);
        n->nchildren = m + 1;
        for (i = 0; i < n->nchildren; i++)
            n->children[i] = init_new(n->ty->base, first);
    } else {
        int total = n->ty->size / scalar_size(n->ty);
        if (m + 1 > total && m != total)
            error_at(first, "initializer string is too long");
        n->children = xcalloc((size_t)total, sizeof *n->children); /* a string is bounded */
        n->nchildren = total;
        for (i = 0; i < n->nchildren; i++)
            n->children[i] = init_new(n->ty->base, first);
    }
    int total = n->ty->size / scalar_size(n->ty);
    uint32_t *w = (uint32_t *)buf;
    for (i = 0; i < total; i++) {
        if (wide)
            n->children[i]->expr = new_const((int32_t)(i < m ? (uint32_t)w[i] : 0), n->ty->base, first);
        else
            n->children[i]->expr = new_const(i < m ? (int)buf[i] : 0, n->ty->base, first);
    }
}

/* A value for node, as after an `=`: braces, a string for a char array, or a
 * scalar's assignment expression (converted as for `=` by the caller). An
 * array, a struct or a union without braces: brace elision. */
static void init_any(Initializer *n) {
    if (tok->len == 1 && tok->loc[0] == '{') {
        init_braced(n);
        return;
    }
    if (is_char_array(n->ty) && is_string_init()) {
        init_string(n);
        return;
    }
    if (is_scalar(n->ty)) { /* the value, converted as for `=` */
        Node *e = require_value(parse_assign());
        if (!is_pointer(n->ty)) { /* a pointer's root checks at its root */
            check_assignable(n->ty, e, e->tok, "an initializer");
            if (is_integer(n->ty) && (is_integer(e->ty) || is_fp(e->ty))) /* 6.7.8p11: a float constant converts too */
                e = convert(e, n->ty);
            if (is_integer(n->ty) && is_const(e) && !curfunc) { /* file-scope only; locals emit IR whose shape must not change */
                n->has_val = 1;
                n->sval = eval_const(e);
                node_free(e);
                return;
            }
        }
        n->expr = e;
        return;
    }
    /* a struct or union without braces: a value of the same type, or elision */
    if (n->ty->kind == TY_STRUCT || n->ty->kind == TY_UNION) {
        Token *remembered = tok; /* back here if it is not a value of the type */
        Node *e = require_value(parse_assign());
        if (same_type(e->ty, n->ty)) { /* qualified or not (6.5.4p7) */
            n->expr = e;
            return;
        }
        tok = remembered;
    }
    if ((n->ty->kind == TY_STRUCT || n->ty->kind == TY_UNION) && !in_braced)
        error_at(tok, "invalid initializer"); /* C99 6.7.8p13: a top-level struct
            needs braces; a union too; inside a list a scalar elides into its first member */
    if (n->ty->kind == TY_UNION && n->nchildren > 0) {
        /* 6.7.9p20-21: elision into a union: one value for its first member */
        init_any(n->children[0]);
        n->active = 0;
        return;
    }
    init_elided(n, 0, 0);
}

/* The braced initializer of node: `{` ... `}`. A node named twice is cleared
 * first. The list: designations (step 5) or values for the next position,
 * separated by `,`, a `,` before `}` allowed. */
/* a designation in a braced list: the [c]s and .m's, then the = and the
 * value (init_any in the named subobject), then the elided continuation from
 * the innermost list out. Returns the list's position after the first designator. */
static int init_designation(Initializer *n0) {
    int cap = 8; /* no fixed limit on the designator chain; grows */
    Initializer **path = xcalloc((size_t)cap, sizeof *path); /* C0 (the list) .. Cn */
    int *posn = xmalloc((size_t)cap * sizeof *posn);
    int depth = 0;
    Initializer *cur = n0;
    for (;;) {
        if (!(tok->len == 1 && (tok->loc[0] == '[' || tok->loc[0] == '.')))
            break;
        if (depth == cap) {
            cap *= 2;
            path = realloc(path, (size_t)cap * sizeof *path);
            posn = realloc(posn, (size_t)cap * sizeof *posn);
        }
        path[depth] = cur;
        if (tok->loc[0] == '[') {
            if (cur->ty->kind != TY_ARRAY)
                error_at(tok, "array index in a non-array initializer");
            advance(); /* the '[' */
            Node *e = require_value(parse_assign());
            if (!is_const(e) || !is_integer(e->ty))
                error_at(e->tok, "array index in an initializer is not constant");
            int c = eval_const(e);
            if (c < 0 || (!cur->ty->unsized && (size_t)c >= (size_t)cur->ty->array_len)) /* a known size only */
                error_at(e->tok, "array index out of bounds in an initializer");
            while (c >= cur->nchildren) /* an unsized array grows to it */
                init_grow(cur);
            posn[depth] = c;
            advance(); /* the ']' */
        } else {
            if (cur->ty->kind != TY_STRUCT && cur->ty->kind != TY_UNION)
                error_at(tok, "field name not in a struct or union initializer");
            advance(); /* the '.' */
            char *mname = xstrndup(tok->loc, (size_t)tok->len);
            Member *m = cur->ty->members;
            int idx = 0;
            while (m && (strlen(m->name) != (size_t)tok->len ||
                         strncmp(m->name, mname, (size_t)tok->len))) {
                m = m->next;
                idx++;
            }
            if (!m)
                error_at(tok, "no member named '%s' in '%s'", mname, type_name(cur->ty));
            if (m->is_flex) /* it cannot be initialized */
                error_at(tok, "initialization of a flexible array member");
            if (cur->ty->kind == TY_UNION) {
                /* C99 6.7.8p19: when a designator switches the active
                 * member, the bits of the previous member are not part of the
                 * new member's value; gcc zeroes them. The emission keeps only
                 * the active member's tree over zeroed bytes, so dropping what
                 * was recorded for the member being left is the zeroing. */
                if (cur->active >= 0 && cur->active != idx)
                    init_clear(cur->children[cur->active]);
                cur->active = idx; /* a union: the designated member */
            }
            posn[depth] = idx;
            advance(); /* the name */
        }
        depth++;
        cur = cur->children[posn[depth - 1]];
    }
    expect("=");
    init_any(cur);
    for (int i = depth - 1; i >= 1; i--) /* the elided tail, innermost out */
        init_elided(path[i], posn[i] + 1, 1);
    int r = posn[0] + 1;
    free(path);
    free(posn);
    return r;
}

/* No value anywhere in the tree: a scalar without expr, a union without active,
 * an array or struct with no child that has one. */
static int init_empty(Initializer *n) {
    if (n->expr || n->has_val) /* a folded value is a value */
        return 0;
    if (n->ty->kind == TY_UNION)
        return n->active < 0;
    if (n->ty->kind == TY_STRUCT || n->ty->kind == TY_ARRAY) {
        for (int i = 0; i < n->nchildren; i++)
            if (!init_empty(n->children[i]))
                return 0;
        return 1;
    }
    return n->expr == 0;
}
static void init_braced(Initializer *n) {
    in_braced++;
    nest_push(tok, "initializer");
    init_braced_body(n);
    nest_depth--;
    in_braced--;
}

static void init_braced_body(Initializer *n) {
    advance(); /* the '{' */
    init_clear(n);
    if (is_scalar(n->ty)) {
        if (tok->len == 1 && tok->loc[0] == '{')
            error_at(tok, "braces around a scalar initializer");
        init_any(n);
        if (tok->len == 1 && tok->loc[0] == ',')
            error_at(tok, "too many initializers for a scalar");
        expect("}");
        return;
    }
    if ((is_char_array(n->ty) || is_wchar_array(n->ty)) && is_string_init()) {
        init_string(n);
        expect("}");
        return;
    }
    if (tok->len == 1 && tok->loc[0] == '}')
        error_at(tok, "empty initializer"); /* C99 6.7.8: the grammar needs at
            least one initializer, for any type, at any nesting */
    int pos = 0; /* the position of the next positional value */
    for (;;) {
        if (tok->len == 1 && tok->loc[0] == '}')
            break;
        if (tok->len == 1 && (tok->loc[0] == '[' || tok->loc[0] == '.')) {
            pos = init_designation(n); /* the list continues after the first */
        } else {
            /* a union: its first member; an array: it grows as it is read */
            int cap = n->ty->kind == TY_UNION ? 1
                    : n->ty->kind == TY_ARRAY ? pos
                    : n->nchildren;
            if (pos >= cap) {
                if (n->ty->kind == TY_ARRAY &&
                    (n->ty->unsized || pos < n->ty->array_len)) {
                    init_grow(n);
                } else {
                    if (n->ty->kind == TY_STRUCT && n->ty->has_fam) /* it is the FAM */
                        error_at(tok, "initialization of a flexible array member");
                    error_at(tok, n->ty->kind == TY_ARRAY
                                   ? "too many initializers for the array"
                                   : n->ty->kind == TY_STRUCT
                                     ? format("too many initializers for 'struct %s'", n->ty->tag)
                                     : format("too many initializers for 'union %s'", n->ty->tag));
                }
            }
            init_any(n->children[pos]);
            if (n->ty->kind == TY_UNION)
                n->active = pos; /* by position: the first member */
            pos++;
        }
        if (tok->len == 1 && tok->loc[0] == ',')
            advance();
    }
    expect("}");
}

/* The bytes of a global's initializer from the tree: the leaves with a value,
 * in the tree's order, at their offsets (an integer constant's bytes, or a
 * pointer's address constant as a Reloc). */
static void global_init_bytes(Initializer *n, uint8_t *buf, Obj *o, int off, Member *m) {
    if (n->expr && (n->ty->kind == TY_STRUCT || n->ty->kind == TY_UNION))
        error_at(n->expr->tok, "initializer is not constant");
    if (n->ty->kind == TY_STRUCT || n->ty->kind == TY_UNION) {
        if (n->ty->kind == TY_UNION) {
            if (n->active < 0)
                return;
            Member *m = n->ty->members;
            for (int i = 0; i < n->active; i++)
                m = m->next;
            global_init_bytes(n->children[n->active], buf, o, off + m->offset, m);
            return;
        }
        Member *mm = n->ty->members;
        for (int i = 0; i < n->nchildren; i++, mm = mm->next)
            global_init_bytes(n->children[i], buf, o, off + mm->offset, mm);
        return;
    }
    if (n->ty->kind == TY_ARRAY) {
        for (int i = 0; i < n->nchildren; i++)
            global_init_bytes(n->children[i], buf, o, off + i * n->ty->base->size, (Member *)0);
        return;
    }
    if (!n->expr && !n->has_val) /* empty scalar: the byte is the zero it already is */
        return;
    int64_t v;
    if (n->has_val) /* the value was folded when the initializer was parsed */
        v = n->sval;
    else {
        Reloc r;
        if (is_pointer(n->ty) && constant_addr(n->expr, &r) && r.sym) { /* the bytes are 0; __main fixes it */
            Reloc *rl = xcalloc(1, sizeof *rl);
            rl->offset = off;
            rl->sym = r.sym;
            rl->addend = r.addend;
            rl->next = o->relocs;
            o->relocs = rl;
            return;
        }
        if (is_pointer(n->ty) && !fits(n->ty, n->expr))
            error_at(n->expr->tok, "a pointer global can only be initialized with 0 or an address constant");
        check_assignable(n->ty, n->expr, n->expr->tok, "an initializer");
        if (!is_const(n->expr))
            error_at(n->expr->tok, "initializer is not constant");
        Node *e = n->expr;
        if (is_integer(n->ty) && is_integer(e->ty))
            e = convert(e, n->ty);
        if (is_fp(n->ty) && (is_integer(e->ty) || is_fp(e->ty))) /* rounded to the element's type */
            e = convert(e, n->ty);
        v = eval_const(e); /* 64 bits, the low bytes are kept */
    }
    if (m && m->bit_width) { /* the value's bits go into the unit */
        int W = m->bit_width, bo = m->bit_offset;
        int A = m->ty->size; /* a long long field spans 8 bytes; the
            32-bit math here dropped the high half of the unit */
        uint64_t mask = W >= 64 ? ~(uint64_t)0 : ((uint64_t)1 << W) - 1;
        uint64_t u = 0;
        for (int k = 0; k < A; k++)
            u |= (uint64_t)buf[off + k] << (8 * k);
        u = (u & ~(mask << (uint64_t)bo)) | ((uint64_t)v & mask) << (uint64_t)bo;
        for (int k = 0; k < A; k++)
            buf[off + k] = (uint8_t)(u >> (8 * k));
        return;
    }
    int sz = is_scalar(n->ty) ? n->ty->size : 4;
    for (int k = 0; k < sz; k++)
        buf[off + k] = (uint8_t)(v >> (8 * k));
}


/* a compound literal (T){...}: after the ')'. It is an lvalue of type T
 * that is initialized when the expression is evaluated. At file scope it is an
 * anonymous global __cK; in a function a new unnamed local of each evaluation.
 * An unsized array is sized by the initializer. */
static Type *parse_global_init(Obj *o, Type *ty, int unsized) {
    in_global_init = 1;
    Type *r = parse_global_init_body(o, ty, unsized);
    in_global_init = 0;
    return r;
}

Node *parse_compound_literal(Type *ty, Token *op) {
    static int complit_counter = 0; /* __c0, __c1, ... */
    char nm[16];
    snprintf(nm, sizeof nm, "__c%d", complit_counter++);
    Obj *o = xcalloc(1, sizeof *o);
    o->name = xstrndup(nm, strlen(nm));
    o->tok = op;
    o->ty = ty;
    Initializer *in = init_new(ty, op);
    init_braced(in); /* the { ... } is already the next token */
    if (ty->kind == TY_ARRAY && ty->unsized) /* an unsized array, sized by the initializer */
        ty = in->ty = array_of(ty->base, in->nchildren);
    o->ty = ty;
    if (in_global_init) {
        /* a global initializer (file scope, or a static): a __cK global,
         * its initializer folded to constant bytes */
        o->is_local = 0;
        declare_file(o);
        o->init = xcalloc(1, (size_t)ty->size);
        if (in_static_init)
            error_at(op, "initializer is not constant"); /* the promoted object's
                address is not an address constant for a static's initializer */
        global_init_bytes(in, o->init, o, 0, (Member *)0);
        init_tree_free(in); /* the tree is folded into the bytes now */
        *prog_tail = o;
        prog_tail = &o->next;
        Node *n = new_node(ND_VAR); /* usable where a named global is */
        n->var = o;
        n->ty = ty;
        n->tok = op;
        return n;
    }
    o->is_local = 1;
    declare(o);
    Node *n = new_node(ND_COMPLIT);
    n->var = o;
    n->init_tree = in;
    n->ty = ty;
    n->tok = op;
    return n;
}

/* The initializer of a global: it is constant and is evaluated into the
 * little-endian bytes of Obj.init (an array's missing elements are zeros).
 * Returns the type (unsized arrays get theirs from the initializer). */
static Type *parse_global_init_body(Obj *o, Type *ty, int unsized) {
    if (ty->kind == TY_ARRAY) { /* the array goes through the tree */
        (void)unsized;
        Initializer *in = init_new(ty, tok);
        if (tok->len == 1 && tok->loc[0] == '{')
            init_braced(in);
        else if ((is_char_array(ty) || is_wchar_array(ty)) && is_string_init())
            init_string(in);
        else
            error_at(tok, "an array initializer needs '{'");
        if (ty->unsized) { /* a [] sized by the initializer */
            if (in->nchildren == 0)
                error_at(tok, "a non-empty initializer for an array of unknown size");
            ty = in->ty = array_of(ty->base, in->nchildren);
        }
        o->init = xcalloc(1, (size_t)ty->size);
        global_init_bytes(in, o->init, o, 0, (Member *)0);
        init_tree_free(in);
        return ty;
    }
    Node *e, *e0 = NULL;
    Initializer *gin = NULL; /* the scalar's tree, freed at the ends */
    if (is_scalar(ty)) { /* the scalar goes through the tree */
        Initializer *in = init_new(ty, tok);
        init_any(in);
        gin = in;
        e = e0 = in->expr;
    } else { /* a struct or union: the tree */
        Initializer *in = init_new(ty, tok);
        init_any(in);
        o->init = xcalloc(1, (size_t)ty->size);
        global_init_bytes(in, o->init, o, 0, (Member *)0);
        init_tree_free(in);
        return ty;
    }
    if (gin->has_val) { /* a scalar's value was folded when it was parsed */
        int n = ty->size;
        o->init = xcalloc(1, (size_t)n);
        for (int k = 0; k < n; k++) /* the value's low n bytes */
            o->init[k] = (uint8_t)(gin->sval >> (8 * k));
        init_tree_free(gin);
        return ty;
    }
    Reloc r;
    if (is_pointer(ty) && !constant_addr(e, &r) && !fits(ty, e))
        error_at(e->tok, "a pointer global can only be initialized with 0 or an address constant");
    check_assignable(ty, e, e->tok, "an initializer");
    if (constant_addr(e, &r)) { /* 0 or the address of a global, with a constant offset */
        o->init = xcalloc(1, 4); /* the 4 bytes are 0; __main fixes the address */
        if (r.sym) {
            o->relocs = xcalloc(1, sizeof *o->relocs);
            o->relocs->sym = r.sym;
            o->relocs->addend = r.addend;
        }
        init_tree_free(gin); /* e is dead after the checks above */
        return ty;
    }
    if (!is_const(e))
        error_at(e->tok, "initializer is not constant");
    if (is_integer(ty) && is_integer(e->ty))
        e = convert(e, ty); /* the value becomes the global's type */
    if (is_fp(ty) && (is_integer(e->ty) || is_fp(e->ty))) /* rounded to the global's type */
        e = convert(e, ty);
    int64_t val = eval_const(e); /* 64 bits, little-endian, low word first */
    int n = is_scalar(ty) ? ty->size : 4;
    o->init = xcalloc(1, (size_t)n);
    for (int k = 0; k < n; k++) /* the value's low n bytes */
        o->init[k] = (uint8_t)(val >> (8 * k));
    init_tree_free(gin);
    if (e != e0) { /* convert() made a new node; the old one died with gin */
        e->lhs = (Node *)0;
        node_free(e);
    }
    return ty;
}

/* A global declaration: 'int' [stars] name [array suffixes] ["=" init]
 * ["," ...] ";". The globals go onto the program list (Obj). */
/* The address of an lvalue (what may stand under & or .m): a global, a
 * .m of such (a bit-field is already an error in expr.c), and [c] over such,
 * which the parser writes *(base +- step) with the step scaled to bytes at
 * parse time. The result is a Reloc. 1 when it applies. */
static int constant_laddr(Node *e, Reloc *r) {
    r->sym = NULL;
    r->addend = 0;
    switch (e->kind) {
    case ND_VAR:
        if (e->var && !e->var->is_local) {
            r->sym = e->var->storage ? e->var->storage->name : e->var->name; /* a static local's global name */
            return 1;
        }
        return 0;
    case ND_MEMBER: {
        Reloc b;
        if (!constant_laddr(e->lhs, &b) || e->member->bit_width)
            return 0;
        r->sym = b.sym;
        r->addend = b.addend + e->member->offset;
        return 1;
    }
    case ND_ADDR:
        return constant_laddr(e->lhs, r); /* the array's decay wraps it */
    case ND_DEREF: { /* e[k] = *(e +- scaled k) */
        Node *s = e->lhs;
        if (s->kind != ND_ADD && s->kind != ND_SUB)
            return constant_laddr(s, r); /* *(arr) or *(p): element 0 */
        Node *base = s->lhs, *step = s->rhs;
        int baddr = is_pointer(base->ty) || base->ty->kind == TY_ARRAY;
        int saddr = is_pointer(step->ty) || step->ty->kind == TY_ARRAY;
        Reloc b;
        if (baddr && !saddr && is_const(step) && constant_laddr(base, &b)) {
            r->sym = b.sym;
            r->addend = b.addend + (s->kind == ND_ADD ? eval_const(step) : -eval_const(step));
            return 1;
        }
        return 0;
    }
    default:
        return 0;
    }
}

/* A constant address value (C99 6.6p9): 0; a global's address (an array
 * name, &g, &g.m, &g.m[k]: the lvalue chains above); and a sum or difference
 * of such with integer constants (under a cast to a pointer type, the
 * relocation is the same as without the cast, and a function's name is one
 * under a cast to a function pointer). The result is a Reloc, with sym NULL
 * when the value is 0. */
static int constant_addr(Node *e, Reloc *r) {
    r->sym = NULL;
    r->addend = 0;
    switch (e->kind) {
    case ND_NUM:
        return e->val == 0;
    case ND_VAR:
        /* a global's name as an address: an array decays, and a struct or
         * union stands under .m or & (a scalar or pointer value is not one) */
        if (e->var && !e->var->is_local &&
            (e->ty->kind == TY_ARRAY || e->ty->kind == TY_STRUCT || e->ty->kind == TY_UNION)) {
            r->sym = e->var->storage ? e->var->storage->name : e->var->name; /* a static local's global name */
            return 1;
        }
        return 0;
    case ND_MEMBER: { /* a decayed member, e.g. g.arr in a value position */
        Reloc b;
        if (!constant_laddr(e->lhs, &b) || e->member->bit_width)
            return 0;
        r->sym = b.sym;
        r->addend = b.addend + e->member->offset;
        return 1;
    }
    case ND_ADDR:
        return constant_laddr(e->lhs, r); /* the address of the lvalue */
    case ND_CAST: /* a cast to a pointer type (C99 6.6p9) */
        if (is_pointer(e->ty)) {
            if (constant_addr(e->lhs, r))
                return 1; /* the relocation is the same as without the cast */
            if (e->ty->base->kind == TY_FUNC && e->lhs->kind == ND_VAR &&
                e->lhs->var && !e->lhs->var->is_local && e->lhs->var->is_function) {
                r->sym = e->lhs->var->name; /* a function's name, to a function pointer */
                return 1;
            }
        }
        return 0;
    case ND_ADD:
    case ND_SUB: {
        Node *a = e->lhs, *b = e->rhs;
        Reloc ar;
        int pa = is_pointer(a->ty) || a->ty->kind == TY_ARRAY; /* an array decays */
        int pb = is_pointer(b->ty) || b->ty->kind == TY_ARRAY;
        if (pa != pb && is_const(pa ? b : a)) {
            if (constant_addr(pa ? a : b, &ar)) {
                Node *k = pa ? b : a; /* the integer step (scaled to bytes) */
                r->sym = ar.sym;
                r->addend = ar.addend + (e->kind == ND_ADD ? eval_const(k) : -eval_const(k));
                return 1;
            }
        }
        return 0;
    }
    default:
        return 0;
    }
}

void parse_global_decl(Type *base, int sclass, int is_inline, Obj **progt, Obj ***tail) {
    (void)progt;
    if (is_inline) /* `inline` here means a non-function declaration */
        error_at(tok, "'inline' on a non-function");
    if (sclass == SC_AUTO || sclass == SC_REGISTER)
        error_at(tok, "storage class not allowed here"); /* not at file scope */
    if (tok->len == 1 && tok->loc[0] == ';') {
        if (spec_tag && spec_tag_outer) /* a bare `struct S;` (tag rule 3) */
            declare_bare_struct_tag();
        advance(); /* a declaration without a declarator */
        return;
    }
    if (sclass == SC_TYPEDEF) {
        /* the names only: each stands for its declarator's type, file scope */
        for (;;) {
            const char *name;
            Token *ntok;
            int unsized = 0;
            Type *ty = parse_declarator(base, &name, &ntok, &unsized, 0);
            (void)unsized;
            int al = spec_attr_align;
            int aval = spec_attr_align_val;
            spec_attr_align = 0;
            spec_attr_align_val = 0;
            int a2 = parse_attrs();
            al_conflict(al, a2, aval);
            if (a2 > al)
                al = a2;
            if (al)
                ty = ty_aligned_to(ty, al);
            if (tok->len == 1 && tok->loc[0] == '=')
                error_at(tok, "typedef '%s' is initialized", name);
            Obj *o = xcalloc(1, sizeof *o);
            o->name = name;
            o->tok = ntok;
            o->ty = ty;
            o->is_typedef = 1;
            declare_name(o);
            if (!(tok->len == 1 && tok->loc[0] == ','))
                break;
            advance();
        }
        expect(";");
        return; /* a typedef is not in the program's object list */
    }
    for (;;) {
        const char *name;
        Token *ntok;
        int unsized = 0;
        Type *ty = parse_declarator(base, &name, &ntok, &unsized, 0);
        int al = spec_attr_align; /* an aligned among the specifiers or after */
        int aval = spec_attr_align_val;
        spec_attr_align = 0;
        spec_attr_align_val = 0;
        int a2 = parse_attrs();
        al_conflict(al, a2, aval);
        if (a2 > al)
            al = a2;
        if (al && ty->kind != TY_FUNC)
            ty = ty_aligned_to(ty, al);
        if (ty->kind == TY_FUNC) {
            /* a function in a comma list of globals (C99 6.7p3) */
            parse_func_one(name, ntok, ty, sclass, is_inline, base);
            if (!(tok->len == 1 && tok->loc[0] == ','))
                break;
            advance();
            continue;
        }
        int has_init = (tok->len == 1 && tok->loc[0] == '=');
        /* C99 6.7p7 and 6.9.2: an object declared without a definition
         * (an extern one, or a tentative one with no initializer) may have an
         * incomplete type, completed later in the unit; only a definition needs
         * it here (a tentative one is checked at the end of the unit, main.c) */
        if (!is_complete_ty(ty) && !unsized && !(base->kind == TY_ARRAY && base->unsized) &&
            !(sclass == SC_EXTERN || !has_init))
            error_at(ntok, "variable '%s' has incomplete type", name);
        /* an array's element type is complete when the array is
         * declared, extern or not */
        if (ty->kind == TY_ARRAY && !is_complete_ty(ty->base))
            error_at(ntok, "array type has incomplete element type");
        Obj *old = lookup(name, (int)strlen(name)); /* ntok is not the name token when the declarator is unnamed (e.g. `int sizeof`) */
        Obj *o;
        if (old) {
            /* several file-scope declarations of one object are one Obj (C99 6.9.2) */
            o = old;
            if (old->is_function)
                error_at(ntok, "conflicting types for '%s'", name);
            if (has_init && o->is_definition)
                error_at(ntok, "redefinition of '%s'", name); /* at most one initializer */
            if (!(ty->kind == TY_ARRAY && ty->unsized) &&
                !(o->ty->kind == TY_ARRAY && o->ty->unsized) &&
                !same_type(o->ty, ty))
                error_at(ntok, "conflicting types for '%s'", name);
            if (sclass == SC_STATIC && !o->is_static)
                error_at(ntok, "static declaration of '%s' follows non-static declaration", name);
            if (o->is_static && sclass != SC_STATIC && sclass != SC_EXTERN)
                error_at(ntok, "non-static declaration of '%s' follows static declaration", name);
            if (sclass == SC_STATIC)
                o->is_static = 1; /* internal linkage is kept (C99 6.2.2p4-5) */
            if (sclass != SC_EXTERN)
                o->is_extern = 0; /* a non-extern declaration makes it a definition */
            if (o->ty->kind == TY_ARRAY && o->ty->unsized &&
                ty->kind == TY_ARRAY && !ty->unsized)
                o->ty = ty; /* the sized declaration completes the array */
        } else {
            o = xcalloc(1, sizeof *o);
            o->name = name;
            o->ty = ty;
            o->tok = ntok;
            o->is_local = 0;
            o->is_static = sclass == SC_STATIC;
            o->is_extern = sclass == SC_EXTERN;
            declare_file(o);
            **tail = o;
            *tail = &o->next;
        }
        if (has_init) {
            advance();
            if (o->ty->kind == TY_ARRAY && o->ty->unsized)
                unsized = 1; /* sized by the initializer (or a completed array) */
            else if (!unsized && base->kind == TY_ARRAY && base->unsized)
                unsized = 1; /* an unsized array the typedef stands for */
            o->ty = parse_global_init(o, o->ty, unsized);
            o->is_definition = 1; /* a definition with these bytes */
            o->is_extern = 0;
        }
        /* 6.9.2p2-3: a non-extern unsized array with no initializer is a tentative
         * definition: completed by a later sized declaration, or by one element at
         * the end of the file (complete_tentative_arrays, main.c). */
        if (tok->len == 1 && tok->loc[0] == ',') {
            advance();
            continue;
        }
        break;
    }
    expect(";");
}

