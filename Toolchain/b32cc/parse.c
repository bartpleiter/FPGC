/* parse.c: the parser's state, the token helpers, the scopes, and parse. */
#include "b32cc.h"
#include "parse.h"
#include <string.h>

Token *tok; /* the current token */

void advance(void) {
    tok = tok->next;
}

Node *new_node(NodeKind kind) {
    Node *n = xcalloc(1, sizeof *n);
    n->kind = kind;
    n->tok = tok;
    n->ty = ty_int;
    return n;
}

/* The identifier t spells (loc is not a C string: it is a pointer into the file). */
static int tok_spells(const Token *t, const char *s) {
    return t->kind == TK_IDENT && (int)strlen(s) == t->len && !strncmp(t->loc, s, (size_t)t->len);
}

void expect(const char *s) {
    if (!tok_is(tok, s))
        error_at(tok, "expected '%s'", s);
    advance();
}

void __attribute__((noreturn)) not_supported(const char *feature) {
    error_at(tok, "'%s' is not supported yet", feature);
}

/* The identifier t (a pointer into the file, with length t->len) is not supported yet. */
void __attribute__((noreturn)) name_not_supported(Token *t) {
    error_at(t, "'%.*s' is not supported yet", t->len, t->loc);
}

/* --- scopes: a stack of scopes, each a list of names; the file scope at the
 * bottom, one per compound statement, one around a for's declaration --- */

Scope *scope;
Obj *curfunc; /* the function being parsed; its locals */
Obj *prog_objs; /* the file-scope object list (a block's extern/static appends here) */
Obj **prog_tail;

void scope_push(void) {
    Scope *s = xcalloc(1, sizeof *s);
    s->outer = scope;
    if (!s->outer) { s->hsz = 512; s->ht = xcalloc((size_t)s->hsz, sizeof(NameEnt *)); } /* the file scope hashes its names from the start */
    s->tail = &s->first;
    scope = s;
}

void scope_pop(void) {
    scope = scope->outer;
}

/* The object named s (a pointer into the file, with length len), from the
 * innermost scope out. */
Obj *lookup(const char *s, int len) {
    for (Scope *sc = scope; sc; sc = sc->outer)
        if (sc->ht) { /* the file scope hashes, the inner ones are short */
            unsigned h = fnv_hash(s, len);
            for (unsigned m = (unsigned)sc->hsz - 1; sc->ht[h & m]; h = (h + 1) & m) {
                const char *n = sc->ht[h & m]->obj->name;
                if (n && (int)strlen(n) == len && !strncmp(n, s, (size_t)len))
                    return sc->ht[h & m]->obj;
            }
        } else
            for (NameEnt *ent = sc->first; ent; ent = ent->next) {
                const char *n = ent->obj->name;
                if (n && (int)strlen(n) == len && !strncmp(n, s, (size_t)len))
                    return ent->obj;
            }
    return NULL;
}

/* an exact name in one scope (the duplicate check's lookup): the scope's
 * hash if it has one, else the short list. */
NameEnt *name_find(Scope *sc, const char *n) {
    int len = (int)strlen(n);
    if (sc->ht) {
        unsigned h = fnv_hash(n, len);
        for (unsigned m = (unsigned)sc->hsz - 1; sc->ht[h & m]; h = (h + 1) & m) {
            const char *e = sc->ht[h & m]->obj->name;
            if (e && !strcmp(e, n))
                return sc->ht[h & m];
        }
        return NULL;
    }
    for (NameEnt *ent = sc->first; ent; ent = ent->next) {
        const char *e = ent->obj->name;
        if (e && (int)strlen(e) == len && !strncmp(e, n, (size_t)len))
            return ent;
    }
    return NULL;
}

void name_hash_enter(Scope *sc, NameEnt *e) { /* open addressed; doubles at half full; any scope, on the first declaration */
    if (!e->obj->name) return;
    if (!sc->ht) { sc->hsz = 16; sc->ht = xcalloc((size_t)sc->hsz, sizeof(NameEnt *)); }
    unsigned h = fnv_hash(e->obj->name, (int)strlen(e->obj->name));
    if (sc->hcnt * 2 > sc->hsz) {
        NameEnt **old = sc->ht;
        sc->ht = xcalloc((size_t)(sc->hsz *= 2), sizeof(NameEnt *));
        sc->hcnt = 0;
        for (NameEnt *t = sc->first; t; t = t->next) name_hash_enter(sc, t);
        free(old);
    }
    while (sc->ht[h & (unsigned)(sc->hsz - 1)]) h = (h + 1) & (unsigned)(sc->hsz - 1);
    sc->ht[h & (unsigned)(sc->hsz - 1)] = e;
    sc->hcnt++;
}

/* Declare o in the current scope (an error on a name already there) and in
 * the function's locals. */
/* The tag named s (a pointer into the file, with length len), from the
 * innermost scope out. */
TagEnt *lookup_tag(const char *s, int len) {
    for (Scope *sc = scope; sc; sc = sc->outer)
        for (TagEnt *e = sc->tags; e; e = e->next)
            if (e->len == len && memcmp(e->name, s, (size_t)len) == 0)
                return e;
    return NULL;
}

/* Declare the tag in the current scope. A tag already defined in the current
 * scope is an error; one in an outer scope is redefined by it: the inner
 * definition's constants are declared in the inner scope, and the tag is
 * found by lookup_tag from the inner scope first. */
void declare_tag(const char *s, int len, TagKind kind, Type *ty, Token *tok) {
    const char *kn = kind == TAG_STRUCT ? "struct" : kind == TAG_UNION ? "union" : "enum";
    for (TagEnt *e = scope->tags; e; e = e->next)
        if (e->len == len && memcmp(e->name, s, (size_t)len) == 0)
            error_at(tok, "redefinition of '%s %s'", kn, s);
    TagEnt *e = xcalloc(1, sizeof *e);
    e->name = xstrndup(s, (size_t)len);
    e->len = len;
    e->kind = kind;
    e->ty = ty;
    e->next = scope->tags;
    scope->tags = e;
}

void declare(Obj *o) {
    if (name_find(scope, o->name)) /* the hash when there is one */
        error_at(o->tok, "redeclaration of '%s'", o->name);
    NameEnt *e = xcalloc(1, sizeof *e);
    e->obj = o;
    *scope->tail = e;
    scope->tail = &e->next; /* O(1) append */
    name_hash_enter(scope, e); /* every scope keeps its hash in step */
    Obj **ltail = &curfunc->locals;
    while (*ltail)
        ltail = &(*ltail)->next;
    *ltail = o;
}

/* whether a function declaration with type newty is compatible with an
 * earlier one of oldty. An unprototyped '()' is compatible with a parameter
 * list only when each parameter's type is unchanged by the default argument
 * promotions; a later unprototyped declaration after a prototype is not; a '()'
 * after a prototype with no parameters is the same function (C99 6.7.5.3p15). */
static int proto_compatible(Type *oldty, Type *newty) {
    /* the base is compared structurally; only the primitives are interned, so a
     * fresh pointer-to-array return type of the definition would fail an identity test */
    if (oldty->kind != TY_FUNC || newty->kind != TY_FUNC || !same_type(oldty->base, newty->base))
        return 0;
    if (oldty->is_oldstyle && newty->is_variadic) /* '()' cannot say '...' */
        return 0;
    if (oldty->is_oldstyle) {
        for (int i = 0; i < newty->nparams; i++) {
            Type *p = unqualified(newty->params[i]);
            if (!same_type(p, promote(p)))
                return 0;
        }
        return 1;
    }
    if (newty->is_oldstyle) { /* '()' after a prototype (C99 6.7.5.3p15):
                                 compatible when each parameter is promotion-stable */
        for (int j = 0; j < oldty->nparams; j++) {
            Type *p = unqualified(oldty->params[j]);
            if (!same_type(p, promote(p)))
                return 0;
        }
        return 1;
    }
    return same_type(oldty, newty);
}

/* a function declaration (prototype), one declarator: the function object is
 * at file scope whether the declaration is at file scope or in a block (C99 6.7p3;
 * a header in an #include in a block declares its functions). The comma lists of
 * several declarators (functions and other objects mixed, C99 6.7p3) are the
 * callers' loops. */
void parse_func_one(const char *name, Token *ntok, Type *ty, int sclass, int is_inline,
                    Type *base) {
    (void)base;
    if (tok_spells(ntok, "main") && ty->base != ty_int)
        error_at(ntok, "'main' must return 'int'");
    Obj *f = lookup(name, (int)strlen(name));
    /* a declaration after the definition (C99 6.7.4p7: the extern of an
     * inline definition) is a declaration, not a definition */
    if (f) {
        if (!f->is_function)
            error_at(ntok, "conflicting types for '%s'", name);
        if (!proto_compatible(f->ty, ty))
            error_at(ntok, "conflicting types for '%s'", f->name);
        if (sclass == SC_STATIC && !f->is_static) /* C99 6.2.2p7: one
            declaration's linkage is fixed by the prior ones */
            error_at(ntok, "static declaration of '%s' follows non-static declaration", name);
        /* C99 6.7.4p7: a later declaration updates the linkage flags:
         * an `extern` one, or one without `inline`, makes the inline definition
         * provide the external definition (an ordinary declaration gets extern's
         * linkage, 6.7.4p6) */
        f->all_inline &= is_inline;
        f->has_extern |= sclass == SC_EXTERN;
    } else {
        f = xcalloc(1, sizeof *f);
        f->name = xstrndup(name, (size_t)strlen(name));
        f->tok = ntok;
        f->is_function = 1;
        f->is_static = sclass == SC_STATIC;
        f->all_inline = 1; /* this prototype is its first declaration */
        f->all_inline &= is_inline;
        f->has_extern |= sclass == SC_EXTERN;
        f->ty = ty;
        *prog_tail = f;
        prog_tail = &f->next;
        declare_file(f);
    }
}

/* a new translation unit: fresh file scope, so each file has its own
 * scopes, tags and typedefs (the tags and typedefs live in the file scope). */
void parser_reset(void) {
    Scope *bot = scope;
    while (bot && bot->outer) bot = bot->outer;
    free(bot ? bot->ht : NULL); /* the old unit's table dies with it */
    scope = NULL;
    curfunc = NULL;
}

Obj *parse(Token *toks) {
    tok = toks;
    scope_push(); /* the file scope */
    {
        /* the predefined va_list type (gcc -m32's: a pointer), before the user's declarations */
        Obj *o = xcalloc(1, sizeof *o);
        o->name = "__builtin_va_list";
        o->tok = tok;
        o->ty = pointer_to(ty_char);
        o->is_typedef = 1;
        declare_name(o);
    }
    prog_objs = NULL;
    prog_tail = &prog_objs; /* the file-scope object list's tail (shared with the blocks) */
    while (tok->kind != TK_EOF) {
        /* a lone ';' at file scope is accepted and
         * ignored, as gcc does (macros that end a function definition) */
        if (tok->len == 1 && tok->loc[0] == ';') {
            advance();
            continue;
        }
        if (!is_decl_start(tok))
            not_supported(tok->loc);
        int sclass = SC_NONE;
        int is_inline = 0;
        Type *base = parse_declspec(&sclass, &is_inline);
        (void)is_inline; /* `inline` on a function is accepted and ignored */
        /* a file-scope function: the declarator's type is a function
         * (a plain name with a parameter list, or a typedef of a function
         * type). Parse the declarator to find out; a non-function is restored
         * and parsed as a global. `static` gives internal linkage; only
         * `static` (or none) may precede a definition here. */
        int allow_func = (sclass == SC_NONE || sclass == SC_STATIC || sclass == SC_EXTERN);
        if (!allow_func) {
            parse_global_decl(base, sclass, is_inline, &prog_objs, &prog_tail);
        } else {
            Token *saved = tok;
            const char *name;
            Token *ntok;
            int unsized = 0;
            Type *ty = parse_declarator(base, &name, &ntok, &unsized, 0);
            if (ty->kind == TY_FUNC && name[0])
                parse_attrs(); /* attributes after a function declarator's ')' */
            if (ty->kind != TY_FUNC || !name[0]) {
                tok = saved;
                parse_global_decl(base, sclass, is_inline, &prog_objs, &prog_tail);
            } else if ((tok->len == 1 && tok->loc[0] == '{')
                       || is_decl_start(tok) /* also struct/union/enum for the K&R list */
                       || tok_is(tok, "*")
                       || tok->kind == TK_IDENT /* an implied-int parameter */
                       || tok_is(tok, "const") || tok_is(tok, "volatile")
                       || tok_is(tok, "register") || tok_is(tok, "static")) {
                /* a definition: reparse the declarator, this time collecting
                 * the parameters in f itself. A declaration list (an
                 * identifier or '*' after the '()') makes it K&R (C99 6.9.1). */
                if (tok_spells(ntok, "main") && ty->base != ty_int)
                    error_at(ntok, "'main' must return 'int'");
                Obj *f = lookup(name, (int)strlen(name));
                if (f && f->is_definition)
                    error_at(ntok, "'%s' is defined twice", f->name);
                if (f && f->is_function && sclass == SC_STATIC && !f->is_static) /* C99 6.2.2p7 */
                    error_at(ntok, "static declaration of '%s' follows non-static declaration", name);
                Type *oldty = f ? f->ty : NULL;
                if (f) {
                    obj_free(f->params); /* the prototype's params are orphaned here */
                    f->params = NULL;
                    f->locals = NULL;
                } else {
                    f = xcalloc(1, sizeof *f);
                    f->name = xstrndup(name, (size_t)strlen(name));
                    f->tok = ntok;
                    f->is_function = 1;
                    f->is_static = sclass == SC_STATIC;
                    f->all_inline = 1; /* this definition is its first declaration */
                    *prog_tail = f;
                    prog_tail = &f->next;
                    declare_file(f);
                }
                f->all_inline &= is_inline; /* a non-inline declaration ends the run */
                f->has_extern |= sclass == SC_EXTERN;
                curfunc = f;
                tok = saved;
                func_params_target = f;
                (void)parse_declarator(base, &name, &ntok, &unsized, 0);
                func_params_target = NULL;
                if (oldty && !oldty->is_oldstyle && !f->ty->is_oldstyle
                    && !proto_compatible(oldty, f->ty)) {
                    /* an unprototyped '()' vs a parameter list: the C99
                     * promotions rule; otherwise the general message */
                    if (oldty->is_oldstyle || f->ty->is_oldstyle)
                        error_at(ntok, "conflicting types for '%s'", f->name);
                    else
                        error_at(ntok, "prototype and definition of '%s' have different types",
                                 f->name);
                }
                /* an old-style '()' declaration against a prototyped
                 * definition still follows the promotions rule (C99 6.7.3.7). */
                if (oldty && oldty->is_oldstyle && !f->ty->is_oldstyle
                    && !proto_compatible(oldty, f->ty))
                    error_at(ntok, "conflicting types for '%s'", f->name);
                if (is_decl_start(tok) /* also struct/union/enum */
                    || tok_is(tok, "*") || tok->kind == TK_IDENT
                    || tok_is(tok, "const") || tok_is(tok, "volatile")
                    || tok_is(tok, "register") || tok_is(tok, "static")) {
                    /* the K&R declaration list (C99 6.9.1): each
                     * declaration ends with ';'; no specifier means 'int'
                     * (C99 6.9.1p9). */
                    f->ty->is_oldstyle = 1;
                    Type *kbase = ty_int; /* a ',' carries the specifiers over */
                    int kneed = 1;
                    for (;;) {
                        while (tok->len == 1 && tok->loc[0] == ';')
                            advance(); /* an empty declaration */
                        if (tok->len == 1 && tok->loc[0] == '{')
                            break; /* the body */
                        if (kneed) {
                            kneed = 0;
                            if (tok->kind == TK_IDENT && !is_type_name(tok))
                                kbase = ty_int; /* the implied int */
                            else {
                                int kpsc;
                                kbase = parse_declspec(&kpsc, NULL);
                                if (kpsc != SC_NONE && kpsc != SC_REGISTER)
                                    error_at(tok, "storage class not allowed here");
                            }
                        }
                        Obj *saved_target = func_params_target;
                        func_params_target = NULL;
                        const char *pname;
                        Token *ptok;
                        int punsized = 0;
                        Type *pty = parse_declarator(kbase, &pname, &ptok, &punsized, 1);
                        func_params_target = saved_target;
                        if (!pname[0])
                            error_at(ptok, "parameter name omitted");
                        if (pty->kind == TY_VOID)
                            error_at(ptok, "variable of type void");
                        if (pty->kind == TY_ARRAY)
                            pty = pointer_to(pty->base); /* an array parameter is a pointer */
                        if (pty->kind == TY_FUNC) /* C99 6.7.5.3p8 */
                            pty = pointer_to(pty);
                        Obj *p = xcalloc(1, sizeof *p);
                        p->ty = pty;
                        p->tok = ptok;
                        p->name = pname;
                        p->is_local = 1;
                        p->is_byref = pty->kind == TY_STRUCT || pty->kind == TY_UNION;
                        Obj **ptail = &f->params;
                        while (*ptail)
                            ptail = &(*ptail)->next;
                        *ptail = p;
                        if (tok->len == 1 && tok->loc[0] == ',') {
                            advance();
                            kneed = 0; /* the next declarator shares the specifiers */
                            continue;
                        }
                        if (!(tok->len == 1 && tok->loc[0] == ';'))
                            break; /* the '{' of the body */
                        advance();
                        kneed = 1; /* the next declaration has its own specifiers */
                    }
                }
                /* give the function type the declared parameter types,
                 * so a call in this file converts its arguments the way the
                 * callee receives them (C99 6.9.1p8-10; the slot width of a
                 * 64-bit argument depends on it). */
                if (f->params) {
                    int n = 0;
                    for (Obj *o = f->params; o; o = o->next)
                        n++;
                    Type **pt = xcalloc((size_t)n, sizeof *pt);
                    int i = 0;
                    for (Obj *o = f->params; o; o = o->next)
                        pt[i++] = o->ty;
                    /* f->ty may be an interned type shared with another
                     * function's 'void()' type; mutating it in place gave that
                     * function these parameters (20000808-1: an empty bar()
                     * stole f's K&R list). Re-intern instead. */
                    f->ty = func_type(f->ty->base, pt, n,
                                      f->ty->is_oldstyle, f->ty->is_variadic);
                }
                if (oldty && !oldty->is_oldstyle && f->ty->is_oldstyle) {
                    /* a K&R definition against a prior prototype is
                     * checked here, with the default argument promotions
                     * (C99 6.7.5.3p20, 6.5.2.2p6). */
                    Obj *o = f->params;
                    for (int i = 0; i < oldty->nparams; i++) {
                        Type *at = o ? o->ty : NULL, *pt = oldty->params[i];
                        if (at && at->kind == TY_FLOAT) at = ty_double;
                        if (at && is_integer(at) && at->size < 4) at = ty_int;
                        if (pt && pt->kind == TY_FLOAT) pt = ty_double;
                        if (pt && is_integer(pt) && pt->size < 4) pt = ty_int;
                        if (!at || !pt || !same_type(at, pt))
                            error_at(ntok, "conflicting types for '%s'", f->name);
                        if (o) o = o->next;
                    }
                    if (o && !oldty->is_variadic)
                        error_at(ntok, "conflicting types for '%s'", f->name);
                }
                for (Obj *p = f->params; p; p = p->next)
                    if (!p->name[0])
                        error_at(p->tok, "parameter name omitted");
                f->is_definition = 1;
                scope_push(); /* the parameters of the body's scope */
                f->locals = f->params; /* the parameters are the first locals */
                for (Obj *p = f->params; p; p = p->next)
                    if (p->name[0])
                        declare_name(p);
                stmt_labels_reset();
                f->body = parse_compound();
                stmt_labels_check(f);
                scope_pop();
                curfunc = NULL; /* back to file scope, so later globals still fold */
            } else if (tok->len == 1 && tok->loc[0] == ',') {
                /* a comma list of functions and other declarators (C99 6.7p3):
                 * the globals' path takes the whole list, one declarator at a time */
                tok = saved;
                parse_global_decl(base, sclass, is_inline, &prog_objs, &prog_tail);
                curfunc = NULL;
            } else if (tok->len == 1 && tok->loc[0] == ';') {
                parse_func_one(name, ntok, ty, sclass, is_inline, base);
                advance(); /* ';' */
                curfunc = NULL;
            } else
                error_at(tok, "expected ';' or '{'");
        }
    }
    for (Obj *s = take_strings(); s; s = s->next) { /* the string literals' globals */
        *prog_tail = s;
        prog_tail = &s->next;
    }
    return prog_objs;
}

/* after a unit is parsed, most of its token list is dead: only the tokens
 * still reachable from the Obj tree are read again (error positions in lower(),
 * label_eq's spelling). The rest -- the bulk of a large file -- go back to the
 * pool here. Survivors are relinked in order and the new head returned (may be
 * NULL, so the caller's later free_tok_strings only frees the survivors). */

static Token **mkset;
static size_t mkcap, mkused;

static void mark_tok(Token *t) {
    if (!t)
        return;
    if (!mkset) {
        mkcap = 1024;
        mkset = xmalloc(mkcap * sizeof *mkset);
        memset(mkset, 0, mkcap * sizeof *mkset);
    }
    size_t h = ((uintptr_t)t >> 3) & (mkcap - 1);
    for (;;) {
        if (!mkset[h])
            break;
        if (mkset[h] == t)
            return;
        h = (h + 1) & (mkcap - 1);
    }
    mkset[h] = t;
    if (++mkused * 2 > mkcap) { /* grow, rehashing what is in */
        size_t nc = mkcap ? mkcap * 2 : 1024;
        Token **ns = xmalloc(nc * sizeof *ns);
        memset(ns, 0, nc * sizeof *ns);
        for (size_t i = 0; i < mkcap; i++)
            if (mkset[i]) {
                size_t j = ((uintptr_t)mkset[i] >> 3) & (nc - 1);
                while (ns[j])
                    j = (j + 1) & (nc - 1);
                ns[j] = mkset[i];
            }
        free(mkset);
        mkset = ns;
        mkcap = nc;
    }
}

static int tok_marked(const Token *t) {
    size_t h = ((uintptr_t)t >> 3) & (mkcap - 1);
    while (mkset[h]) {
        if (mkset[h] == t)
            return 1;
        h = (h + 1) & (mkcap - 1);
    }
    return 0;
}

static void mark_node(Node *n);

static void mark_init(Initializer *in) {
    if (!in)
        return;
    mark_tok(in->tok);
    mark_node(in->expr);
    for (int i = 0; i < in->nchildren; i++)
        mark_init(in->children[i]);
}

static void mark_obj(Obj *o);

static void mark_node(Node *n) {
    while (n) {
        mark_tok(n->tok);
        mark_node(n->lhs); mark_node(n->rhs);
        mark_node(n->cond); mark_node(n->then); mark_node(n->els);
        mark_node(n->init); mark_node(n->inc); mark_node(n->body);
        mark_init(n->init_tree);
        if (n->kind == ND_CALL)
            mark_node(n->args); /* a call's args are a Node chain (expr.c) */
        else if (n->kind == ND_SWITCH) /* its args are a CRef chain (stmt.c) */
            for (struct CRef *cr = (struct CRef *)n->args; cr; cr = cr->next)
                mark_node(cr->n);
        /* only the var's own token, not its tree: a local's Obj hangs off
         * the locals chain, and an initializer node's var points back at it --
         * recursing through var would spin. A compound literal's var is a bare
         * Obj (no body, no locals). */
        if (n->var)
            mark_tok(n->var->tok);
        n = n->next;
    }
}

static void mark_obj(Obj *o) {
    while (o) {
        mark_tok(o->tok);
        mark_node(o->body);
        if (o->locals)
            mark_obj(o->locals); /* the params are among these */
        else if (o->params)
            mark_obj(o->params);
        for (struct Label *l = o->labels; l; l = l->next)
            mark_tok(l->tok); /* lower()'s label_eq reads the spelling */
        if (o->storage)
            mark_tok(o->storage->tok);
        o = o->next;
    }
}

Token *tok_sweep(Obj *o, Token *toks) {
    if (mkcap)
        memset(mkset, 0, mkcap * sizeof *mkset);
    mkused = 0;
    mark_obj(o);
    Token *head = NULL, **tail = &head;
    while (toks) {
        Token *next = toks->next;
        if (tok_marked(toks)) {
            *tail = toks;
            tail = &toks->next;
        } else
            free_tok1(toks); /* structs, and their own strings; from_macro's
                                share the macro body's, which pp_reset frees */
        toks = next;
    }
    *tail = NULL;
    tok = NULL; /* the parser's cursor (the EOF token) just went back to the pool */
    return head;
}
