/* type.c: the types of b32cc. */
#include "b32cc.h"
#include "parse.h" /* the current token, for the array check's error */
#include <string.h>

Type *ty_void, *ty_bool, *ty_char, *ty_uchar, *ty_short, *ty_ushort, *ty_int, *ty_uint, *ty_long,
    *ty_ulong, *ty_llong, *ty_ullong, *ty_float, *ty_double, *ty_ldouble;
static int inited;
static void init(void) {
    if (inited)
        return;
    inited = 1;
    ty_void = xcalloc(1, sizeof *ty_void);
    ty_void->kind = TY_VOID;
    ty_void->align = 1;
    ty_bool = xcalloc(1, sizeof *ty_bool);
    ty_bool->kind = TY_BOOL;
    ty_bool->size = ty_bool->align = 1;
    ty_bool->is_unsigned = 1;
    ty_char = xcalloc(1, sizeof *ty_char); /* plain char is signed, as in gcc -m32 */
    ty_char->kind = TY_CHAR;
    ty_char->size = ty_char->align = 1;
    ty_uchar = xcalloc(1, sizeof *ty_uchar);
    ty_uchar->kind = TY_CHAR;
    ty_uchar->size = ty_uchar->align = 1;
    ty_uchar->is_unsigned = 1;
    ty_short = xcalloc(1, sizeof *ty_short);
    ty_short->kind = TY_SHORT;
    ty_short->size = 2;
    ty_short->align = 2;
    ty_ushort = xcalloc(1, sizeof *ty_ushort);
    ty_ushort->kind = TY_SHORT;
    ty_ushort->size = 2;
    ty_ushort->align = 2;
    ty_ushort->is_unsigned = 1;
    ty_int = xcalloc(1, sizeof *ty_int);
    ty_int->kind = TY_INT;
    ty_int->size = ty_int->align = 4;
    ty_uint = xcalloc(1, sizeof *ty_uint);
    ty_uint->kind = TY_INT;
    ty_uint->size = ty_uint->align = 4;
    ty_uint->is_unsigned = 1;
    ty_long = xcalloc(1, sizeof *ty_long);
    ty_long->kind = TY_LONG;
    ty_long->size = ty_long->align = 4;
    ty_ulong = xcalloc(1, sizeof *ty_ulong);
    ty_ulong->kind = TY_LONG;
    ty_ulong->size = ty_ulong->align = 4;
    ty_ulong->is_unsigned = 1;
    ty_llong = xcalloc(1, sizeof *ty_llong); /* 8 bytes, aligned to 4 (gcc -m32) */
    ty_llong->kind = TY_LLONG;
    ty_llong->size = 8;
    ty_llong->align = 4;
    ty_ullong = xcalloc(1, sizeof *ty_ullong);
    ty_ullong->kind = TY_LLONG;
    ty_ullong->size = 8;
    ty_ullong->align = 4;
    ty_ullong->is_unsigned = 1;
    ty_float = xcalloc(1, sizeof *ty_float); ty_float->kind = TY_FLOAT; /* aligned to 4 like long long */
    ty_float->size = ty_float->align = 4;
    ty_double = xcalloc(1, sizeof *ty_double); ty_double->kind = TY_DOUBLE;
    ty_double->size = 8;
    ty_double->align = 4;
    ty_ldouble = xcalloc(1, sizeof *ty_ldouble); ty_ldouble->kind = TY_LDOUBLE; /* C99 6.2.5p10 */
    ty_ldouble->size = 8;
    ty_ldouble->align = 4;
}

/* Caches so that the same pointer or function type is the same pointer. */
struct cached { Type *ty; struct cached *next; };
static struct cached *ptr_cache, *qual_cache; /* the same qualified type */

static Type *cache_add(Type *t, struct cached **list) {
    struct cached *c = xcalloc(1, sizeof *c);
    c->ty = t;
    c->next = *list;
    *list = c;
    return t;
}

void types_init(void) { init(); }

Type *pointer_to(Type *base) {
    init();
    for (struct cached *c = ptr_cache; c; c = c->next)
        if (c->ty->base == base)
            return c->ty;
    Type *t = ty_new();
    t->kind = TY_PTR;
    t->size = t->align = 4;
    t->base = base;
    return cache_add(t, &ptr_cache);
}

Type *array_of(Type *base, int len) {
    init();
    /* the size is an int, so a type whose elements do not fit is an
     * error, not a truncated one (C99 6.7.5.2p8-9: too many elements); a VLA
     * gets len 1 here (decl.c) and its real size is computed at the decl */
    if (len > 0 && base->size > 0 && (long long)len * base->size > 0x7fffffffLL)
        fatal("array type is too large");
    /* an element whose alignment is above its size (a char
     * typedef `aligned(4)') leaves no place for it; gcc refuses the array */
    if (base->size > 0 && base->align > base->size)
        error_at(tok, "alignment of array elements is greater than element size");
    Type *t = ty_new();
    t->kind = TY_ARRAY;
    t->size = (int)((long long)len * base->size); /* a 2 GB array: len * size does not fit in int */
    t->align = base->align;
    t->base = base;
    t->array_len = len;
    return t;
}

/* the function type cache is bucketed by return type, parameter count
 * and the two call-convention flags, so a lookup touches only the bucket
 * instead of every function type declared so far */
#define FUNC_BUCKETS 512
static struct cached *func_hash[FUNC_BUCKETS];

static unsigned func_hash_index(Type *ret, int nparams, int is_oldstyle, int is_variadic)
{
    unsigned h = ((unsigned long)ret >> 2) * 31u;
    h = h * 7u + (unsigned)nparams;
    h = h * 3u + (unsigned)is_oldstyle * 2u + (unsigned)is_variadic;
    return (h ^ (h >> 9)) & (FUNC_BUCKETS - 1);
}

Type *func_type(Type *ret, Type **params, int nparams, int is_oldstyle, int is_variadic) {
    init();
    unsigned h = func_hash_index(ret, nparams, is_oldstyle, is_variadic);
    for (struct cached *c = func_hash[h]; c; c = c->next) {
        Type *t = c->ty;
        if (t->base != ret || t->nparams != nparams || t->is_oldstyle != is_oldstyle ||
            t->is_variadic != is_variadic)
            continue;
        int same = 1;
        for (int i = 0; i < nparams; i++)
            if (!same_type(t->params[i], params[i]))
                same = 0;
        if (same)
            return t;
    }
    Type *t = ty_new();
    t->kind = TY_FUNC;
    t->align = 1;
    t->base = ret;
    t->params = params;
    t->nparams = nparams;
    t->is_oldstyle = is_oldstyle; /* an empty '()': the arguments are not checked */
    t->is_variadic = is_variadic; /* ', ...' */
    struct cached *c = xcalloc(1, sizeof *c);
    c->ty = t;
    c->next = func_hash[h]; /* bucketed, the flat func_cache list is gone */
    func_hash[h] = c;
    return t;
}

int is_integer(const Type *ty) { return ty->kind >= TY_BOOL && ty->kind <= TY_LLONG; }
int is_fp(const Type *ty) { /* long double */
    return ty->kind == TY_FLOAT || ty->kind == TY_DOUBLE || ty->kind == TY_LDOUBLE;
}
/* long double has double's bits, so double's arithmetic is its arithmetic. */
int fp_is_double(const Type *ty) {
    return ty->kind == TY_DOUBLE || ty->kind == TY_LDOUBLE;
}

int is_pointer(const Type *ty) {
    return ty->kind == TY_PTR;
}

int is_scalar(const Type *ty) { return is_integer(ty) || is_pointer(ty) || is_fp(ty); }

/* The C rank of an integer type: char 1, short 2, int 3, long 4. */
static int rank(const Type *t) {
    switch (t->kind) {
    case TY_BOOL:
    case TY_CHAR:
        return 1;
    case TY_SHORT:
        return 2;
    case TY_INT:
        return 3;
    case TY_LONG:
        return 4;
    case TY_LLONG: /* the rank above long's */
        return 5;
    default:
        return 0;
    }
}

Type *promote(Type *t) {
    init();
    switch (t->kind) {
    case TY_BOOL:
    case TY_CHAR:
    case TY_SHORT:
        return ty_int; /* the integer promotions (C99 6.3.1.1) */
    default:
        return t;
    }
}

/* The usual arithmetic conversions of two integer types (C99 6.3.1.8).
 * Both are promoted; the bigger rank wins,
 * and an unsigned of the smaller rank makes the result unsigned of the
 * bigger rank. */
Type *common_type(Type *a, Type *b) {
    init();
    if (a == b) /* same type both sides, the ra == rb case below */
        return promote(a);
    a = promote(a);
    b = promote(b);
    int ra = rank(a), rb = rank(b);
    if (ra == rb)
        return a->is_unsigned || b->is_unsigned ? (a->is_unsigned ? a : b) : a;
    Type *big = ra > rb ? a : b, *sml = ra > rb ? b : a;
    if (!sml->is_unsigned)
        return big;
    if (big->kind == TY_LLONG) /* an unsigned int or long with a long long: it holds every value */
        return big;
    return big->is_unsigned ? big : (big == ty_int ? ty_uint : ty_ulong);
}

/* the unqualified type under a qualified one. */
Type *unqualified(Type *t) { return t->origin ? t->origin : t; }

/* A qualified copy caches a memcpy of its origin, so one made while a
 * struct/union was still incomplete (a `const struct S *` in a prototype
 * before `struct S { ... };`) would stay incomplete forever.  After the
 * completion, refresh those copies in place: they mirror the origin exactly
 * except for the qualifier bits and the origin link. */
void type_refresh_qualified(Type *t) {
    for (struct cached *q = qual_cache; q; q = q->next)
        if (q->ty->origin == t) {
            int c = q->ty->is_const, v = q->ty->is_volatile;
            memcpy(q->ty, t, sizeof *t);
            q->ty->is_const = c;
            q->ty->is_volatile = v;
            q->ty->origin = t;
        }
}

/* a qualified copy of t: a copy of its unqualified type with the flags
 * set and origin pointing to it. Qualifiers on an array go to its element
 * (C99 6.7.3p5), also through a typedef of an array. */
Type *qualified(Type *t, int c, int v) {
    init();
    t = unqualified(t);
    if (t->kind == TY_ARRAY) {
        Type *a = array_of(qualified(t->base, c, v), t->array_len);
        a->unsized = t->unsized;
        a->vla_node = t->vla_node;
        return a;
    }
    for (struct cached *q = qual_cache; q; q = q->next)
        if (q->ty->origin == t && q->ty->is_const == c && q->ty->is_volatile == v)
            return q->ty;
    Type *q = xcalloc(1, sizeof *q);
    memcpy(q, t, sizeof *q);
    q->is_const = c;
    q->is_volatile = v;
    q->origin = t;
    return cache_add(q, &qual_cache);
}

int same_type(const Type *a, const Type *b) {
    a = unqualified((Type *)a);
    b = unqualified((Type *)b);
    if (a == b)
        return 1;
    if (a->kind != b->kind)
        return 0;
    switch (a->kind) {
    case TY_VOID:
        return 1;
    case TY_BOOL:
    case TY_CHAR:
    case TY_SHORT:
    case TY_INT:
    case TY_LONG:
    case TY_LLONG:
        return a->is_unsigned == b->is_unsigned;
    case TY_FLOAT: case TY_DOUBLE:
        return 1;
    case TY_LDOUBLE: /* its own type, like double but not double */
        return b->kind == TY_LDOUBLE;
    case TY_PTR:
        /* the pointee's own qualifiers must match as well */
        return a->base->is_const == b->base->is_const &&
               a->base->is_volatile == b->base->is_volatile && same_type(a->base, b->base);
    case TY_ARRAY:
        return (a->vla_node == NULL) == (b->vla_node == NULL) && /* a VLA dim is not a constant one */
               (a->unsized || b->unsized || /* 6.7.5.2p6: an array of unknown size is compatible with any length */
                a->array_len == b->array_len) &&
               same_type(a->base, b->base);
    case TY_FUNC:
        /* a variadic and a fixed function type are different */
        if (a->is_variadic != b->is_variadic || a->nparams != b->nparams ||
            !same_type(a->base, b->base))
            return 0;
        for (int i = 0; i < a->nparams; i++)
            if (!same_type(a->params[i], b->params[i]))
                return 0;
        return 1;
    case TY_STRUCT:
    case TY_UNION:
        return 0; /* the same type only when it is the same definition (a == b) */
    }
    return 0;
}

/* The name of a type in a message: `struct S`, `union U`, `struct <anonymous>`.
 * For the other kinds, its keyword (enough for the messages that need it). */
char *type_name(Type *t) {
    if (t->kind == TY_STRUCT || t->kind == TY_UNION) {
        const char *k = t->kind == TY_STRUCT ? "struct" : "union";
        if (t->tag)
            return format("%s %s", k, t->tag);
        return format("%s <anonymous>", k);
    }
    if (t == ty_void)
        return xstrndup("void", 4);
    if (t->kind == TY_BOOL) /* the type may be qualified */
        return xstrndup("_Bool", 5);
    if (t->kind == TY_FLOAT) return xstrndup("float", 5);
    if (t->kind == TY_DOUBLE) return xstrndup("double", 6);
    if (t->kind == TY_LDOUBLE) return xstrndup("long double", 11);
    const char *s = NULL;
    if (t->kind >= TY_CHAR && t->kind <= TY_LONG) {
        s = t->is_unsigned
                ? (t->kind == TY_LLONG ? "unsigned long long"
                     : t->kind == TY_LONG ? "unsigned long"
                     : t->kind == TY_INT ? "unsigned int"
                     : t->kind == TY_SHORT ? "unsigned short" : "unsigned char")
                : (t->kind == TY_LLONG ? "long long"
                     : t->kind == TY_CHAR ? "char"
                     : t->kind == TY_SHORT ? "short"
                     : t->kind == TY_INT ? "int" : "long");
    }
    if (!s)
        s = "unknown type";
    return xstrndup(s, strlen(s));
}

/* every type allocated during parsing is linked here; after
 * compile_files nothing reads Type any more (opt/legal/emit/isel have no
 * reference to it), so ty_gc_free reclaims the whole pile at once. The
 * static types above are not linked and stay alive. */
static Type *gc_list;
Type *ty_new(void) {
    Type *t = xcalloc(1, sizeof *t);
    t->gc_next = gc_list;
    gc_list = t;
    return t;
}
void ty_gc_free(void) {
    int cnt = 0;
    for (Type *t = gc_list; t; cnt++) {
        Type *n = t->gc_next;
        for (struct Member *m = t->members; m; ) {
            struct Member *mn = m->next;
            free((void *)m->name);
            free(m); /* m->tok died with the unit's tokens */
            m = mn;
        }
        free((void *)t->tag);
        free(t->params);
        free(t);
        t = n;
    }
    gc_list = NULL;
}
