/* expr.c: the expressions: the precedence levels, the calls, and the constant expressions. */
#include "b32cc.h"
#include "parse.h"
#include <string.h>

static Node *decay(Node *e);
static int is_lvalue(Node *n); /* used by the lvalue conversion below */
Node *require_value(Node *e) {
    if (e->ty == ty_void)
        error_at(e->tok, "using the value of a 'void' call");
    e = decay(e);
    if (is_lvalue(e))
        e->ty = unqualified(e->ty);
    return e;
}

int is_const(Node *n); /* defined below; used by the null pointer constant */

/* The null pointer constant: an integer constant expression with value 0
 * (C99 6.3.2.3p3), whatever its form or type: 0*7, (int)0, 1-1, (0?0:0),
 * 0L, 0u, 0ULL. */
static int zero_const(Node *e) {
    return is_integer(e->ty) && is_const(e) && eval_const(e) == 0;
}

/* A place where an operand is read as a value: the value of a struct or
 * union is an address, not something an operator computes, so these
 * operators refuse it. */
void require_scalar(Node *e) {
    if (e->ty->kind == TY_STRUCT || e->ty->kind == TY_UNION)
        error_at(e->tok, "'%s' used where a scalar is required", type_name(e->ty));
}

int fits(Type *ty, Node *e) {
    Type *f = e->ty;
    if (same_type(f, ty))
        return 1;
    if ((is_integer(f) || is_fp(f)) && (is_integer(ty) || is_fp(ty)))
        return 1; /* any arithmetic type converts to any other (C99
                     6.7.4.3p10: a return value or assignment converts as
                     6.3.4 says, int -> float included) */
    if (is_pointer(ty) && is_integer(f) && zero_const(e))
        return 1;
    if (ty->kind == TY_BOOL && is_pointer(f))
        return 1; /* C99 6.3.1.2 -- a pointer converts to _Bool */
    if (is_pointer(ty) && is_pointer(f)) {
        Type *tb = ty->base, *fb = f->base;
        /* pointers to functions: compatible if either pointee has no
         * prototype (an unprototyped function's address fits anywhere) and
         * the return types are the same. */
        if (tb->kind == TY_FUNC && fb->kind == TY_FUNC &&
            (tb->is_oldstyle || fb->is_oldstyle) && same_type(tb->base, fb->base))
            return 1;
        /* from T1 * to T2 *: the pointee's unqualified type is the same
         * (or one pointee is void), and T2's pointee keeps every qualifier
         * T1's pointee had. */
        if (same_type(tb, fb) || unqualified(tb) == ty_void || unqualified(fb) == ty_void)
            return (tb->is_const || !fb->is_const) && (tb->is_volatile || !fb->is_volatile);
    }
    return 0;
}

/* the one compatibility check and error for =, arguments, returns, and
 * initializers (docs, line 696): dropping a pointee's qualifier is
 * `assignment discards qualifiers`, otherwise the context's message. */
void check_assignable(Type *ty, Node *e, Token *at, const char *what) {
    if (fits(ty, e))
        return;
    if (is_pointer(ty) && is_pointer(e->ty) &&
        (same_type(ty->base, e->ty->base) || unqualified(ty->base) == ty_void ||
         unqualified(e->ty->base) == ty_void))
        error_at(at, "assignment discards qualifiers");
    error_at(at, "incompatible type for %s", what);
}

/* The value of e converted to ty: an ND_CAST, or e itself when it is already
 * of that type. */
Node *convert(Node *e, Type *ty) {
    if (e->ty == ty)
        return e;
    Node *n = new_node(ND_CAST);
    n->lhs = e;
    n->ty = ty;
    n->tok = e->tok;
    return n;
}

/* e * the constant c, the scaling of pointer arithmetic (a no-op at 1). */
static Node *scale_const(Node *e, int c) {
    if (is_integer(e->ty) && e->ty->size == 8) /* a long long index; the address is 32 bits */
        e = convert(e, ty_int);
    if (c == 1)
        return e;
    Node *n = new_node(ND_MUL);
    n->lhs = e;
    n->rhs = new_node(ND_NUM);
    n->rhs->tok = e->tok;
    n->rhs->val = c;
    return n;
}

static Node *node_clone(Node *n);
static Node *vla_size_node(Type *t, Token *op);

/* e * sizeof(element); a variably modified element's size is run-time */
static Node *scale_elem(Node *e, Type *et, Token *op) {
    if (has_vla_dim(et)) {
        if (is_integer(e->ty) && e->ty->size == 8)
            e = convert(e, ty_int);
        Node *n = new_node(ND_MUL);
        n->lhs = e;
        if (et->vla_saved) { /* a VLA typedef: the size saved at its declaration (C99 6.7.7p3) */
            Node *sv = new_node(ND_VLASIZE);
            sv->ty = ty_uint;
            sv->var = et->vla_saved;
            n->rhs = sv;
        } else
            n->rhs = vla_size_node(et, op);
        return n;
    }
    return scale_const(e, et->size);
}


/* The usual arithmetic conversions of a binary op between two integers
 * (C99 6.3.1.8): both operands are converted to the common type; a shift
 * promotes each operand. */
static void conv_bin(Node *n) {
    /* a pointer operand of *, /, %, <<, >>, & | ^ is a constraint
     * violation (C99 6.5.5p2, 6.5.7p2, 6.5.10-12) */
    if ((is_pointer(n->lhs->ty) || is_pointer(n->rhs->ty)) &&
        (n->kind == ND_MUL || n->kind == ND_DIV || n->kind == ND_MOD ||
         n->kind == ND_SHL || n->kind == ND_SHR ||
         n->kind == ND_BITAND || n->kind == ND_BITOR || n->kind == ND_BITXOR))
        error_at(n->tok, "invalid operand");
    /* a pointer and a floating operand have no
     * common type: 1.0 + p is a constraint violation, not a conversion of the pointer */
    if (n->kind != ND_LOGAND && n->kind != ND_LOGOR &&
        ((is_pointer(n->lhs->ty) && is_fp(n->rhs->ty)) ||
         (is_fp(n->lhs->ty) && is_pointer(n->rhs->ty))))
        error_at(n->tok, "invalid operands");
    if (is_fp(n->lhs->ty) || is_fp(n->rhs->ty)) { /* C99 6.3.1.8 */
        if (n->kind == ND_LOGAND || n->kind == ND_LOGOR) { n->ty = ty_int; return; }
        if (n->kind == ND_SHL || n->kind == ND_SHR)
            error_at(n->tok, "invalid operands to shift");
        Type *ct = (fp_is_double(n->lhs->ty) || fp_is_double(n->rhs->ty)) ? (Type *)ty_double : ty_float;
        n->lhs = convert(n->lhs, ct); n->rhs = convert(n->rhs, ct);
        n->ty = (n->kind >= ND_EQ && n->kind <= ND_LE) ? (Type *)ty_int : ct; /* the comparisons */
        return;
    }
    if (!is_integer(n->lhs->ty) || !is_integer(n->rhs->ty))
        return;
    if (n->kind == ND_LOGAND || n->kind == ND_LOGOR) {
        /* logical ops: no operand conversions; the result is int 0/1 */
        n->ty = ty_int;
        return;
    }
    if (n->kind == ND_SHL || n->kind == ND_SHR) {
        n->lhs = convert(n->lhs, promote(n->lhs->ty));
        n->rhs = convert(n->rhs, promote(n->rhs->ty));
        n->ty = n->lhs->ty;
        return;
    }
    Type *ct = common_type(n->lhs->ty, n->rhs->ty);
    n->lhs = convert(n->lhs, ct);
    n->rhs = convert(n->rhs, ct);
    n->ty = ct;
}

static Node *parse_primary(void);

/* The lvalues: a non-array variable, *e, e[i] (built as *( e + i )),
 * e.m and e->m (a struct value is always an address, so these are). */
static int is_lvalue(Node *n) {
    if (n->kind == ND_VAR)
        return n->var->ty->kind != TY_ARRAY;
    if (n->kind == ND_CALL) /* a call is a value, not an lvalue */
        return 0;
    if (n->kind == ND_MEMBER)
        return is_lvalue(n->lhs); /* the base of e.m must be one */
    if (n->kind == ND_COMPLIT)
        return 1; /* a compound literal is an lvalue, arrays too
                     (C99 6.5.2.5p5; it decays when read as a value) */
    return n->kind == ND_DEREF;
}

/* does a struct or union have a const member at any depth (through
 * arrays and nested aggregates, not through pointers)? */
static int has_const_member(const Type *t) {
    t = unqualified((Type *)t);
    while (t->kind == TY_ARRAY)
        t = t->base; /* an array member with const elements */
    if (t->kind != TY_STRUCT && t->kind != TY_UNION)
        return 0;
    for (const Member *m = t->members; m; m = m->next)
        if (m->ty->is_const || has_const_member(m->ty))
            return 1;
    return 0;
}

/* is this lvalue (with its qualified type) modifiable? A modifiable
 * lvalue is one that is not const, not an array, and not a struct or union
 * with a const member at any depth (docs, line 695). */
static int is_modifiable(Node *e) {
    Type *t = e->ty;
    if (t->is_const)
        return 0;
    if (t->kind == TY_ARRAY)
        return 0;
    return !((t->kind == TY_STRUCT || t->kind == TY_UNION) && has_const_member(t));
}

/* A binary node of kind, with the operands (rhs may be null). */
static Node *bin_node(NodeKind kind, Node *l, Node *r, Token *op) {
    Node *n = new_node(kind);
    n->lhs = l;
    n->rhs = r;
    n->tok = op;
    return n;
}

/* A constant integer node of type ty. */
Node *new_const(int32_t v, Type *ty, Token *t) {
    Node *n = new_node(ND_NUM);
    n->tok = t;
    n->val = v;
    n->ty = ty;
    return n;
}

/* The suffix of the number at tok, from its source text (the token's length
 * includes it), as bit flags: bit 0 for 'u', bit 1 for one 'l', bit 2 for
 * 'll'. 0 for no suffix. */
static int num_suffix(Token *t) {
    const char *p = t->loc;
    while (*p == '0' || *p == 'x' || *p == 'X' || (*p >= '1' && *p <= '9')
           || (*p >= 'a' && *p <= 'f') || (*p >= 'A' && *p <= 'F'))
        p++;
    int suf = 0;
    int nl = 0;
    while (*p == 'u' || *p == 'U' || *p == 'l' || *p == 'L') {
        if (*p == 'u' || *p == 'U')
            suf |= 1;
        else
            nl++;
        p++;
    }
    if (nl >= 1)
        suf |= 2;
    if (nl >= 2)
        suf |= 4; /* long long */
    return suf;
}

/* The type of an integer constant (6.4.4.1), the full C99 table with
 * long long: the first type of the constant's list that holds the value.
 * Error when it needs more than unsigned long long. */
static Type *const_type(Token *t, uint64_t v) {
    int hex = t->loc[0] == '0' && (t->loc[1] == 'x' || t->loc[1] == 'X');
    int oct = !hex && t->loc[0] == '0' && t->len > 1
              && t->loc[1] >= '0' && t->loc[1] <= '7';
    int suf = num_suffix(t);
    if (t->too_big)
        error_at(t, "integer constant is too large");
    if (suf & 1) { /* u, ul, ull: the first unsigned type of the list that holds v */
        if (suf & 4) /* ull: the list is unsigned long long int alone */
            return ty_ullong;
        if (v <= 0xFFFFFFFF)
            return (suf & 2) ? ty_ulong : ty_uint;
        return ty_ullong; /* long is 32 bits: the list passes it to unsigned long long */
    }
    if (suf & 2) { /* l, ll */
        if (suf & 4) { /* ll: long long (and unsigned long long for hex and octal) */
            if (v <= 0x7FFFFFFFFFFFFFFFULL)
                return ty_llong;
            if (hex || oct)
                return ty_ullong;
            error_at(t, "integer constant is too large");
        }
        if (v <= 0x7FFFFFFF) /* l: the list starts with long */
            return ty_long;
        if ((hex || oct) && v <= 0xFFFFFFFF) /* the list has unsigned long */
            return ty_ulong;
        if (v <= 0x7FFFFFFFFFFFFFFFULL) /* long long */
            return ty_llong;
        if (hex || oct) /* the list has unsigned long long */
            return ty_ullong;
        error_at(t, "integer constant is too large");
    }
    if (hex || oct) { /* int, unsigned int, (long), unsigned long, long long, unsigned long long */
        if (v <= 0x7FFFFFFF)
            return ty_int;
        if (v <= 0xFFFFFFFF)
            return ty_uint;
        if (v <= 0x7FFFFFFFFFFFFFFFULL)
            return ty_llong;
        return ty_ullong;
    }
    if (v <= 0x7FFFFFFF) /* decimal: int, then long long */
        return ty_int;
    if (v <= 0x7FFFFFFFFFFFFFFFULL)
        return ty_llong;
    error_at(t, "integer constant is too large");
    return ty_int;
}

/* A call: e is a function name or a function-pointer expression; the current
 * token is after the '('. The arguments are checked against the parameters. */
static Node *parse_call(Node *e) {
    Type *fty; /* the type of the called function */
    Node *n = new_node(ND_CALL);
    n->tok = e->tok;
    if (e->kind == ND_VAR && e->var->is_function) { /* a call by name */
        n->func = e->var;
        fty = e->var->ty;
    } else {
        e = decay(e); /* an array or a function used as a value */
        if (is_pointer(e->ty) && e->ty->base->kind == TY_FUNC) {
            n->lhs = e; /* called through the pointer in lhs */
            fty = e->ty->base;
        } else {
            error_at(e->tok, "called object is not a function");
            fty = ty_int;
            n->func = (Obj *)0;
        }
    }
    int checked = !fty->is_oldstyle; /* unprototyped: the arguments are not checked */
    const char *fname = n->func ? n->func->name : NULL;
    /* the name is part of the format, not of the substituted piece */
    const char *fmt_bad = fname ? "wrong number of arguments for '%s': expected %d, got %d"
                                : "wrong number of arguments: expected %d, got %d";
    Node **tail = &n->args;
    int count = 0;
    if (!(tok->len == 1 && tok->loc[0] == ')')) {
        nest_push(tok, "call argument"); /* g(g(...g(1)...)) recurses here */
        for (;;) {
            if (checked && count >= fty->nparams && !fty->is_variadic) {
                if (fname) {
                    error_at(e->tok, fmt_bad, fname, fty->nparams, count + 1);
                } else {
                    error_at(e->tok, fmt_bad, fty->nparams, count + 1);
                }
            }
            Node *a = require_value(parse_assign());
            Type *pty = (fty->params && count < fty->nparams) ? fty->params[count] : NULL;
            if (pty) {
                if (!fty->is_oldstyle) /* an unprototyped call only warns */
                    check_assignable(pty, a, a->tok, "an argument");
                if (is_integer(pty) && is_integer(a->ty))
                    a = convert(a, pty);
            } else if (fty->is_variadic && (is_integer(a->ty) || a->ty == ty_float)) {
                /* past the named parameters, the default argument promotions
                 * (and float to double, C99 6.5.2.2p7) */
                a = convert(a, is_integer(a->ty) ? promote(a->ty) : ty_double);
            }
            *tail = a;
            tail = &a->next;
            count++;
            if (!(tok->len == 1 && tok->loc[0] == ','))
                break;
            advance();
        }
        nest_depth--;
    }
    expect(")");
    n->nargs = count;
    if (checked && count != fty->nparams && !fty->is_variadic) {
        if (fname) {
            error_at(e->tok, fmt_bad, fname, fty->nparams, count);
        } else {
            error_at(e->tok, fmt_bad, fty->nparams, count);
        }
    }
    n->ty = fty->base;
    return n;
}

static Node *parse_postfix_of(Node *e); /* a postfix of a compound literal */

static Node *parse_postfix(void) {
    return parse_postfix_of(parse_primary());
}

static Node *parse_postfix_of(Node *e) {
    for (;;) {
        if (tok_is(tok, "++") || tok_is(tok, "--")) {
            Token *op = tok;
            int plus = tok_is(tok, "++");
            advance();
            if (!is_lvalue(e))
                error_at(op, "not an lvalue");
            if (!is_modifiable(e))
                error_at(op, "assignment of read-only location");
            require_scalar(e);
            if (is_pointer(e->ty) && unqualified(e->ty->base) == ty_void)
                error_at(op, "arithmetic on a 'void *'");
            Node *n = new_node(plus ? ND_POST_INC : ND_POST_DEC);
            n->lhs = e;
            n->val = is_pointer(e->ty) ? e->ty->base->size : 1; /* the step */
            n->ty = unqualified(e->ty); /* the value is unqualified */
            e = n;
        } else if (tok->len == 1 && tok->loc[0] == '(') {
            advance();
            e = parse_call(e);
        } else if (tok->len == 1 && tok->loc[0] == '[') {
            Token *op = tok;
            advance();
            nest_push(op, "subscript"); /* a[a[...a[0]...]] recurses here */
            Node *idx = require_value(parse_expr());
            expect("]");
            nest_depth--;
            Node *base = require_value(e);
            Node *n = new_node(ND_DEREF);
            n->tok = op;
            if (is_pointer(base->ty) && is_integer(idx->ty)) {
                if (unqualified(base->ty->base) == ty_void)
                    error_at(op, "arithmetic on a 'void *'"); /* p[i] is *(p + i) */
                n->lhs = bin_node(ND_ADD, base, scale_elem(idx, base->ty->base, op), op);
                n->ty = base->ty->base;
            } else if (is_integer(base->ty) && is_pointer(idx->ty)) {
                if (unqualified(idx->ty->base) == ty_void)
                    error_at(op, "arithmetic on a 'void *'"); /* 1[a]: the index is the pointer */
                n->lhs = bin_node(ND_ADD, idx, scale_elem(base, idx->ty->base, op), op);
                n->ty = idx->ty->base;
            } else
                error_at(op, "cannot subscript two integers");
            e = n;
        } else if ((tok->len == 1 && tok->loc[0] == '.') || tok_is(tok, "->")) {
            int arrow = tok_is(tok, "->");
            Token *op = tok;
            advance();
            if (tok->kind != TK_IDENT)
                error_at(tok, "expected a member name");
            Token *mtok = tok;
            advance();
            /* the struct's own qualifiers (from the lvalue, or from the
             * pointer's pointee) are added to the member's type; the lvalue
             * keeps them, so read them before require_value unqualified the
             * node's type */
            Type *lty = is_lvalue(e) ? e->ty : NULL;
            Node *l = require_value(e);
            Type *lt = lty ? lty : l->ty;
            Type *st = NULL;
            if (arrow) {
                if (is_pointer(lt))
                    st = lt->base; /* the struct the pointer points at */
                else if (lt->kind == TY_ARRAY)
                    st = lt->base; /* array decay, as require_value did */
            } else
                st = lt;
            char *mname = xstrndup(mtok->loc, (size_t)mtok->len); /* loc is not a C string */
            if (!st || (st->kind != TY_STRUCT && st->kind != TY_UNION))
                error_at(op, "request for member '%s' in something not a struct or union",
                         mname);
            if (!st->is_complete)
                error_at(mtok, "invalid use of incomplete type '%s'", type_name(st));
            Member *m = NULL;
            for (Member *mm = st->members; mm; mm = mm->next)
                if (strlen(mm->name) == (size_t)mtok->len && !strncmp(mm->name, mname, mtok->len))
                    m = mm;
            if (!m)
                error_at(mtok, "no member named '%s' in '%s'", mname, type_name(st));
            Node *n = new_node(ND_MEMBER);
            n->tok = op;
            if (arrow) {
                Node *d = bin_node(ND_DEREF, l, NULL, op);
                d->ty = st; /* *p is a struct or union: the value is the address */
                n->lhs = d;
            } else
                n->lhs = l;
            n->member = m;
            /* a bit-field narrower than 32 bits has type int in
             * expressions, of any declared type (gcc -m32 promotes a
             * 3- or 31-bit long long field to int but keeps a 35-bit one in
             * its declared type); gen_bitfield narrows a 64-bit unit's value
             * to a register to match */
            n->ty = (m->bit_width && m->bit_width < 32) ? ty_int : m->ty;
            /* the struct's qualifiers are added to the member's type */
            if ((st->is_const && !n->ty->is_const) || (st->is_volatile && !n->ty->is_volatile))
                n->ty = qualified(n->ty, st->is_const || n->ty->is_const,
                                  st->is_volatile || n->ty->is_volatile);
            e = n;
        } else
            break;
    }
    return e;
}

/* a copy of an expression subtree: a type's bound node is shared by every
 * expression of that type, and two sizeof trees may both embed it. */
static Node *node_clone(Node *n) {
    if (!n)
        return NULL;
    Node *c = xcalloc(1, sizeof *c);
    *c = *n;
    c->next = NULL;
    c->lhs = node_clone(n->lhs);
    c->rhs = node_clone(n->rhs);
    c->cond = node_clone(n->cond);
    c->then = node_clone(n->then);
    c->els = node_clone(n->els);
    c->init = node_clone(n->init);
    c->inc = node_clone(n->inc);
    c->body = node_clone(n->body);
    c->init_tree = NULL;
    if (n->kind == ND_CALL) { /* args is a Node chain (expr.c) */
        Node *a = NULL, **tail = &a;
        for (Node *p = n->args; p; p = p->next) {
            Node *q = node_clone(p);
            q->next = NULL;
            *tail = q;
            tail = &q->next;
        }
        c->args = a;
    }
    return c;
}

/* sizeof of a variably modified type: the product of its bounds at this point */
static Node *vla_size_node(Type *t, Token *op) {
    if (t->kind == TY_ARRAY) {
        Node *d = t->vla_node ? node_clone(t->vla_node) : new_const(t->array_len, ty_int, op);
        Node *m = new_node(ND_MUL);
        m->lhs = d;
        m->rhs = vla_size_node(t->base, op);
        m->ty = ty_uint;
        return m;
    }
    return new_const(t->size, ty_uint, op);
}

static Node *parse_unary(void) {
    if (tok_is(tok, "+")) {
        advance();
        nest_push(tok, "unary operator");
        Node *n = parse_unary();
        nest_depth--;
        require_value(n);
        require_scalar(n);
        /* the unary + of an integer promotes it */
        if (is_integer(n->ty))
            n = convert(n, promote(n->ty));
        return n;
    }
    if (tok->kind == TK_PUNCT && tok->len == 1 &&
        (tok->loc[0] == '-' || tok->loc[0] == '!' || tok->loc[0] == '~')) {
        NodeKind kind = tok->loc[0] == '-' ? ND_NEG : tok->loc[0] == '!' ? ND_NOT : ND_BITNOT;
        Token *op = tok;
        advance();
        nest_push(op, "unary operator"); /* !!...!x recurses here */
        Node *n = new_node(kind);
        n->lhs = parse_unary();
        nest_depth--;
        require_value(n->lhs);
        require_scalar(n->lhs);
        if (kind == ND_BITNOT && !is_integer(n->lhs->ty)) /* ~ needs an integer
            operand (C99 6.5.3.3); a double is scalar but not integer */
            error_at(op, "invalid operand of '~'");
        if (kind == ND_NEG && is_pointer(n->lhs->ty)) /* 6.5.3.3p1 */
            error_at(op, "invalid operand of '-'");
        /* the unary - and ~ of an integer promote it */
        if (kind != ND_NOT && is_integer(n->lhs->ty)) {
            n->lhs = convert(n->lhs, promote(n->lhs->ty));
            n->ty = n->lhs->ty;
        } else if (kind != ND_NOT && is_fp(n->lhs->ty)) /* -double */
            n->ty = n->lhs->ty;
        return n;
    }
    if (tok->len == 1 && tok->loc[0] == '*') {
        Token *op = tok;
        advance();
        nest_push(op, "unary operator");
        Node *l = require_value(parse_unary());
        nest_depth--;
        if (!is_pointer(l->ty))
            error_at(op, "the operand of '*' is not a pointer");
        if (unqualified(l->ty->base) == ty_void)
            error_at(op, "dereferencing a 'void *'");
        Node *n = bin_node(ND_DEREF, l, NULL, op);
        n->ty = l->ty->base;
        return n;
    }
    if (tok->len == 1 && tok->loc[0] == '&') {
        Token *op = tok;
        advance();
        nest_push(op, "unary operator");
        Node *l = parse_unary();
        nest_depth--;
        if (l->kind == ND_MEMBER && l->member->bit_width)
            error_at(op, "cannot take the address of a bit-field");
        if (l->kind == ND_VAR && l->var->is_register)
            error_at(op, "address of register variable '%s' requested", l->var->name);
        if (!(l->kind == ND_VAR || is_lvalue(l)))
            error_at(op, "not an lvalue");
        Node *n = bin_node(ND_ADDR, l, NULL, op);
        n->ty = pointer_to(l->ty); /* &a of an array is a pointer to the array */
        return n;
    }
    if (tok_is(tok, "++") || tok_is(tok, "--")) {
        Token *op = tok;
        int plus = tok_is(tok, "++");
        advance();
        nest_push(op, "unary operator");
        Node *l = parse_unary();
        nest_depth--;
        if (!is_lvalue(l))
            error_at(op, "not an lvalue");
        if (!is_modifiable(l))
            error_at(op, "assignment of read-only location");
        require_scalar(l);
        if (is_pointer(l->ty) && unqualified(l->ty->base) == ty_void)
            error_at(op, "arithmetic on a 'void *'");
        Node *n = new_node(plus ? ND_PRE_INC : ND_PRE_DEC);
        n->lhs = l;
        n->val = is_pointer(l->ty) ? l->ty->base->size : 1; /* the step */
        n->ty = unqualified(l->ty); /* the value is unqualified */
        return n;
    }
    if (tok_is(tok, "sizeof")) { /* below */
        Token *op = tok;
        advance();
        Type *ty;
        Node *src = NULL; /* the operand, if an expression: for a saved VLA bound */
        if (tok->len == 1 && tok->loc[0] == '(') {
            advance();
            if (is_type_name_start(tok))
                ty = parse_type_name(); /* the type-name form */
            else {
                Node *e = parse_expr(); /* a full expression (assignment, comma: 6.5.3.4, 6.5.1); the operand is not evaluated */
                if (e->kind == ND_MEMBER && e->member->bit_width)
                    error_at(op, "sizeof of a bit-field");
                ty = e->ty;
                src = e;
            }
            expect(")");
            if (tok->len == 1 && tok->loc[0] == '{') { /* sizeof of a compound literal */
                Node *cl = parse_compound_literal(ty, op);
                return new_const(cl->ty->size, ty_uint, op);
            }
        } else {
            Node *e = parse_unary(); /* sizeof unary: no decay */
            if (e->kind == ND_MEMBER && e->member->bit_width)
                error_at(op, "sizeof of a bit-field");
            ty = e->ty;
            src = e; /* 6.5.3.4p2: sizeof a VLA object does not re-evaluate its bound */
        }
        if (ty == ty_void)
            error_at(op, "sizeof of 'void' is not allowed");
        if (ty->kind == TY_FUNC) /* sizeof of a function (no decay) */
            error_at(op, "invalid application of 'sizeof' to a function type");
        if (ty->kind == TY_STRUCT || ty->kind == TY_UNION) {
            if (!ty->is_complete)
                error_at(op, "invalid use of incomplete type '%s'", type_name(ty));
            return new_const(ty->size, ty_uint, op); /* sizeof is an unsigned int */
        }
        if (ty->kind == TY_ARRAY && ty->unsized)
            error_at(op, "incomplete"); /* an array that is never completed
                has no size (C99 6.5.3.4p1); the declaration sites replace an
                unsized type once an initializer fixes it, so unsized here means
                no definition ever gave it a size */
        if (has_vla_dim(ty)) { /* sizeof of a variably modified type is run-time */
            Node *n = new_node(ND_VLASIZE);
            n->ty = ty_uint; /* sizeof yields an unsigned int */
            if (src && src->kind == ND_VAR)
                n->var = src->var; /* the bound value saved at its declaration */
            else if (ty->vla_saved) /* a VLA typedef: the size saved at the declaration (C99 6.7.7p3) */
                n->var = ty->vla_saved;
            else
                n->lhs = vla_size_node(ty, op);
            return n;
        }
        if (!is_integer(ty) && !is_pointer(ty) && ty->kind != TY_ARRAY && !is_fp(ty)) /* sizeof float and double is their size */
            not_supported("this sizeof");
        return new_const(ty->size, ty_uint, op); /* sizeof is an unsigned int */
    }
    if (tok->len == 1 && tok->loc[0] == '(' && tok->next && is_type_name_start(tok->next)) {
        /* a cast: '(' type-name ')' unary */
        Token *op = tok;
        advance();
        {
            Type *ty = parse_type_name();
            expect(")");
            nest_push(op, "cast"); /* a nested cast recurses here too */
            if (tok->len == 1 && tok->loc[0] == '{') { /* a compound literal (T){...} */
                Node *cl = parse_postfix_of(parse_compound_literal(ty, op));
                nest_depth--;
                return cl;
            }
            Node *e = parse_unary(); /* the operand (arrays decay) */
            nest_depth--;
            /* a cast to void (qualified or not) takes a void operand: C99
             * 6.5.4p2, 6.3.2.2 -- the value is only discarded (Duktape's `(void) bump()`) */
            if (!(unqualified(ty) == ty_void && unqualified(e->ty) == ty_void))
                e = require_value(e);
            /* a cast between an object pointer and a function pointer is
             * accepted, a null pointer constant included: an
             * explicit cast goes that way in both directions (SQLite's
             * `(void *)f`, `(char *)f`, `(int (*)(void))p`). */
            if (unqualified(ty) != ty_void && /* a qualified void is void */
                (!(is_scalar(ty) &&
                   (is_scalar(e->ty) || e->ty->kind == TY_FUNC)) ||
                 (is_pointer(ty) && is_fp(e->ty)) ||
                 (is_fp(ty) && (is_pointer(e->ty) || e->ty->kind == TY_FUNC))))
                error_at(op, "invalid cast");
            /* a cast to a pointer needs an integer or pointer operand
             * (C99 6.5.4); a double is neither, and a function designator is not
             * one either. a cast to a floating type takes an arithmetic
             * operand (6.5.4p4): not a pointer, not a function. */
            Node *n = new_node(ND_CAST);
            n->lhs = e;
            n->ty = ty;
            n->tok = op;
            return n;
        }
    }
    return parse_postfix();
}

/* A string literal: every TK_STR in a row is one literal; its bytes and a 0
 * go to an anonymous global __sK (char[K+1]), and it is that global, so it
 * decays to a char * like any array. */
static Obj *strings = NULL;
static Obj **strtail = &strings;
static int nstrings = 0;

Obj *take_strings(void) {
    Obj *s = strings;
    strings = NULL;
    strtail = &strings;
    return s;
}

static Node *parse_string_literal(void) {
    Token *first = tok;
    int len = 0;
    int wide = 0;
    for (Token *t = tok; t->kind == TK_STR; t = t->next) {
        len += t->str_len;
        wide = wide || t->wide;
    }
    uint8_t *buf = xcalloc(1, wide ? (size_t)(len + 1) * 4 : (size_t)len + 1);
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
    char nm[16];
    int nmlen = snprintf(nm, sizeof nm, "__s%d", nstrings++);
    Obj *o = xcalloc(1, sizeof *o);
    o->name = xstrndup(nm, (size_t)nmlen);
    o->tok = first;
    o->ty = wide ? array_of(ty_long, len + 1) : array_of(ty_char, len + 1);
    o->is_local = 0;
    o->init = buf;
    *strtail = o;
    strtail = &o->next;
    declare_file(o);
    Node *n = new_node(ND_VAR);
    n->var = o;
    n->ty = o->ty;
    n->tok = first;
    return n;
}

/* The identifier t spells s (loc is not a C string: a pointer into the file). */
static int tok_spells_id(const Token *t, const char *s) {
    return t->kind == TK_IDENT && (int)strlen(s) == t->len && !strncmp(t->loc, s, (size_t)t->len);
}

static Node *parse_primary(void) {
    if (tok->kind == TK_NUM || tok->kind == TK_CHAR) {
        Node *n = new_node(ND_NUM);
        n->val = (int64_t)tok->val; /* the value may be 64 bits */
        if (tok->kind == TK_NUM && tok->is_float) { /* the bits of the double (a float narrows first);
                the bits sit in tok->val */
            double d;
            uint64_t bits;
            memcpy(&d, &tok->val, 8);
            if (tok->is_float == 2)
                d = (double)(float)d;
            memcpy(&bits, &d, 8);
            n->val = (int64_t)bits;
            n->ty = tok->is_float == 2 ? ty_float : tok->is_float == 3 ? ty_ldouble : ty_double;
        } else if (tok->kind == TK_NUM)
            n->ty = const_type(tok, tok->val);
        else if (tok->wide)
            n->ty = ty_long; /* a wide character constant is a long */
        advance();
        return n;
    }
    if (tok->kind == TK_STR)
        return parse_string_literal();
    if (is_unsupported_kw(tok)) /* _Generic, _Alignof, ... */
        error_at(tok, "'%.*s' is not supported", tok->len, tok->loc);
    if (tok->kind == TK_IDENT) {
        if (tok->len == 8 && !strncmp(tok->loc, "__func__", 8) && curfunc && curfunc->name) {
            /* inside a function, __func__ is a string literal of the name. */
            size_t slen = strlen(curfunc->name);
            char nm[16];
            int nmlen = snprintf(nm, sizeof nm, "__s%d", nstrings++);
            Obj *so = xcalloc(1, sizeof *so);
            so->name = xstrndup(nm, (size_t)nmlen);
            so->tok = tok;
            so->ty = array_of(ty_char, (int)slen + 1);
            so->is_local = 0;
            so->init = xcalloc(1, slen + 1);
            memcpy(so->init, curfunc->name, slen);
            *strtail = so;
            strtail = &so->next;
            declare_file(so);
            Node *sn = new_node(ND_VAR);
            sn->var = so;
            sn->ty = so->ty;
            sn->tok = tok;
            advance();
            return sn;
        }
        /* the variadic builtins are primary expressions */
        if (tok->next && tok->next->kind == TK_PUNCT && tok->next->len == 1 &&
            tok->next->loc[0] == '(') {
            const char *bn =
                tok_spells_id(tok, "__builtin_va_start")    ? "start" :
                tok_spells_id(tok, "__builtin_va_arg")      ? "arg" :
                tok_spells_id(tok, "__builtin_va_copy")     ? "copy" :
                tok_spells_id(tok, "__builtin_va_end")      ? "end" : NULL;
            if (bn) {
                Token *ntok = tok;
                advance(); /* the name */
                expect("(");
                Node *l = require_value(parse_assign());
                if (!strcmp(bn, "arg")) {
                    if (!(tok->len == 1 && tok->loc[0] == ','))
                        error_at(tok, "the second argument is missing");
                    advance(); /* the ',' before the type name */
                    Type *t = parse_type_name();
                    expect(")");
                    if (is_integer(t) && t->size < 4)
                        error_at(ntok, "type '%s' is promoted when passed through '...'",
                                 type_name(t));
                    Node *n = new_node(ND_VA_ARG);
                    n->lhs = l;
                    n->ty = t;
                    n->tok = ntok;
                    return n;
                }
                if (!strcmp(bn, "end")) {
                    expect(")");
                    Node *n = new_node(ND_VA_END);
                    n->lhs = l;
                    n->ty = ty_void;
                    n->tok = ntok;
                    return n;
                }
                if (!(tok->len == 1 && tok->loc[0] == ','))
                    error_at(tok, "the second argument is missing");
                advance();
                Node *second = parse_assign();
                expect(")");
                if (strcmp(bn, "start") == 0) {
                    Node *n = new_node(ND_VA_START);
                    n->lhs = l;
                    n->rhs = second; /* last: a name, otherwise ignored */
                    n->ty = ty_void;
                    n->tok = ntok;
                    return n;
                }
                /* copy: dst = src */
                Node *n = new_node(ND_ASSIGN);
                n->lhs = l;
                n->rhs = second;
                n->ty = l->ty;
                n->tok = ntok;
                return n;
            }
        }
        /* __builtin_offsetof ( type-name , designator ): an ND_NUM, unsigned int,
         * the byte offset of the member. */
        if (tok_spells_id(tok, "__builtin_offsetof") && tok->next &&
            tok->next->kind == TK_PUNCT && tok->next->len == 1 && tok->next->loc[0] == '(') {
            Token *ntok = tok;
            advance(); /* the name */
            expect("(");
            Type *t = parse_type_name();
            if (!(tok->len == 1 && tok->loc[0] == ','))
                error_at(tok, "the second argument is missing");
            advance();
            if (tok->kind != TK_IDENT)
                error_at(tok, "expected a member name");
            int off = 0;
            Type *cur = t;
            for (;;) { /* the designator: an identifier, then any chain of .m and [c] */
                char *mname = xstrndup(tok->loc, (size_t)tok->len);
                if (!cur || (cur->kind != TY_STRUCT && cur->kind != TY_UNION))
                    error_at(ntok,
                             "request for member '%s' in something not a struct or union",
                             mname);
                if (!cur->is_complete)
                    error_at(tok, "invalid use of incomplete type '%s'", type_name(cur));
                Member *m = NULL;
                for (Member *mm = cur->members; mm; mm = mm->next)
                    if (strlen(mm->name) == (size_t)tok->len && !strncmp(mm->name, mname, tok->len))
                        m = mm;
                if (!m)
                    error_at(tok, "no member named '%s' in '%s'", mname, type_name(cur));
                if (m->bit_width)
                    error_at(ntok, "cannot apply 'offsetof' to a bit-field");
                off += m->offset;
                cur = m->ty;
                advance();
                int again = 0;
                for (;;) {
                    if (tok->len == 1 && tok->loc[0] == '[') {
                        advance();
                        Node *c = require_value(parse_primary()); /* c: an integer constant */
                        if (c->kind != ND_NUM || !is_integer(c->ty))
                            error_at(tok, "array subscript is not an integer");
                        if (c->val < 0)
                            error_at(tok, "array subscript is negative");
                        expect("]");
                        if (cur->kind != TY_ARRAY)
                            error_at(tok, "cannot subscript two integers");
                        off += (int)c->val * cur->base->size;
                        cur = cur->base;
                    } else if (tok->len == 1 && tok->loc[0] == '.') {
                        advance();
                        if (tok->kind != TK_IDENT)
                            error_at(tok, "expected a member name");
                        again = 1;
                        break;
                    } else
                        break;
                }
                if (!again)
                    break;
            }
            expect(")");
            return new_const(off, ty_uint, ntok);
        }
        Obj *o = lookup(tok->loc, tok->len);
        if (!o && vla_bound_params) /* a parameter's VLA bound may name an earlier parameter */
            for (Obj *p = *vla_bound_params; p; p = p->next)
                if ((int)strlen(p->name) == tok->len && !memcmp(p->name, tok->loc, (size_t)tok->len)) {
                    o = p;
                    break;
                }
        if (o && o->is_typedef)
            error_at(tok, "unexpected type name '%.*s'", tok->len, tok->loc);
        if (!o) {
            if (tok->next && tok->next->len == 1 && tok->next->loc[0] == '(')
                error_at(tok, "undeclared function '%.*s'", tok->len, tok->loc);
            error_at(tok, "undeclared name '%.*s'", tok->len, tok->loc);
        }
        if (o->is_enum_const) {
            Node *n = new_node(ND_NUM); /* an enum constant: an 'int' constant */
            n->val = o->enum_val;
            n->ty = ty_int;
            advance();
            return n;
        }
        Node *n = new_node(ND_VAR);
        n->var = o;
        n->ty = o->ty;
        advance();
        return n;
    }
    if (tok->len == 1 && tok->loc[0] == '(') {
        advance();
        nest_push(tok, "parenthesized expression");
        Node *e = parse_expr();
        expect(")");
        nest_depth--;
        return e;
    }
    error_at(tok, "expected an expression");
}

/* An array used as a value becomes a pointer to its first element
 * (an ND_ADDR of it, of pointer type). a function used as a value
 * becomes a pointer to it (an ND_ADDR of it, except under & and sizeof). */
static Node *decay(Node *e) {
    if (e->ty->kind == TY_FUNC) {
        Node *n = bin_node(ND_ADDR, e, NULL, e->tok);
        n->ty = pointer_to(e->ty);
        return n;
    }
    if (e->ty->kind != TY_ARRAY)
        return e;
    if (e->kind == ND_VAR && e->var->is_register)
        error_at(e->tok, "address of register variable '%s' requested", e->var->name);
    Node *n = bin_node(ND_ADDR, e, NULL, e->tok);
    n->ty = pointer_to(e->ty->base);
    return n;
}

/* A left-associative level: (spelling, node kind, swap operands) for each op. */
typedef struct Op {
    const char *s;
    NodeKind kind;
    int swap; /* for > and >=: parse the other way round, so they become < and <= */
} Op;

static Node *parse_binops(Node *(*higher)(void), const Op *ops, int nops) {
    Node *l = higher();
    for (;;) {
        int k = -1;
        for (int i = 0; i < nops; i++)
            if (tok_is(tok, ops[i].s)) {
                k = i;
                break;
            }
        if (k < 0)
            return l;
        l = require_value(l); /* an operand of the operator: a value */
        advance();
        Node *r = require_value(higher());
        require_scalar(l); /* an operator reads its operands as values */
        require_scalar(r);
        Node *n = new_node(ops[k].kind);
        n->lhs = ops[k].swap ? r : l;
        n->rhs = ops[k].swap ? l : r;
        if (n->kind == ND_LT || n->kind == ND_LE)
            n->is_unsigned_cmp = is_pointer(n->lhs->ty);
        conv_bin(n);
        l = n;
    }
}

static Node *parse_mul(void) {
    return parse_binops(parse_unary, (Op[]){{"*", ND_MUL, 0}, {"/", ND_DIV, 0}, {"%", ND_MOD, 0}},
                        3);
}
/* + and - see the pointers: p + i and i + p scale i, p - i scales, and
 * p - q (of the same pointer type) is (p - q) / the size, of int type. */
static Node *parse_add(void) {
    Node *l = parse_mul();
    for (;;) {
        int add = tok_is(tok, "+");
        int sub = tok_is(tok, "-");
        if (!add && !sub)
            return l;
        Token *op = tok;
        NodeKind kind = add ? ND_ADD : ND_SUB;
        l = require_value(l);
        advance();
        Node *r = require_value(parse_mul());
        require_scalar(l); /* an operator reads its operands as values */
        require_scalar(r);
        if (is_pointer(l->ty) && is_integer(r->ty)) {
            if (unqualified(l->ty->base) == ty_void)
                error_at(op, "arithmetic on a 'void *'");
            Node *n = bin_node(kind, l, scale_elem(r, l->ty->base, op), op);
            n->ty = l->ty;
            l = n;
        } else if (is_integer(l->ty) && is_pointer(r->ty)) {
            if (unqualified(r->ty->base) == ty_void)
                error_at(op, "arithmetic on a 'void *'");
            Node *n = bin_node(kind, r, scale_elem(l, r->ty->base, op), op);
            n->ty = r->ty;
            l = n;
        } else if (is_pointer(l->ty) && is_pointer(r->ty)) {
            if (unqualified(l->ty->base) == ty_void || unqualified(r->ty->base) == ty_void)
                error_at(op, "arithmetic on a 'void *'");
            if (add)
                error_at(op, "adding two pointers");
            /* C99 6.5.6p9: qualified and unqualified versions of the same type */
            if (!same_type(unqualified(l->ty->base), unqualified(r->ty->base)))
                error_at(op, "subtracting pointers of different types");
            Node *d = bin_node(ND_SUB, l, r, op);
            d->ty = ty_int;
            /* the element size may be run-time (a VLA's row, C99
             * 6.5.6p9); scale_elem builds the divisor the way p + i scales */
            Node *n = bin_node(ND_DIV, d, scale_elem(new_const(1, ty_int, op), l->ty->base, op), op);
            n->ty = ty_int;
            l = n;
        } else {
            Node *n = bin_node(kind, l, r, op);
            conv_bin(n);
            l = n;
        }
    }
}
static Node *parse_shift(void) {
    return parse_binops(parse_add, (Op[]){{"<<", ND_SHL, 0}, {">>", ND_SHR, 0}}, 2);
}
static Node *parse_relational(void) {
    Node *l = parse_shift();
    for (;;) {
        int lt = tok_is(tok, "<");
        int le = tok_is(tok, "<=");
        int gt = tok_is(tok, ">");
        int ge = tok_is(tok, ">=");
        if (!lt && !le && !gt && !ge)
            return l;
        Token *op = tok;
        int swap = gt || ge;
        l = require_value(l);
        advance();
        Node *r = require_value(parse_shift());
        require_scalar(l); /* an operator reads its operands as values */
        require_scalar(r);
        if (is_pointer(l->ty) != is_pointer(r->ty))
            error_at(op, "comparing a pointer with an integer");
        Node *n = bin_node(le || ge ? ND_LE : ND_LT, swap ? r : l, swap ? l : r, op);
        /* the comparisons of integers use the common type, and are unsigned
         * when it is; the result is an int */
        if (is_pointer(n->lhs->ty))
            n->is_unsigned_cmp = 1;
        else if (is_integer(n->lhs->ty) && is_integer(n->rhs->ty)) {
            Type *ct = common_type(n->lhs->ty, n->rhs->ty);
            n->lhs = convert(n->lhs, ct);
            n->rhs = convert(n->rhs, ct);
            n->is_unsigned_cmp = ct->is_unsigned;
        } else if (is_fp(n->lhs->ty) || is_fp(n->rhs->ty)) {
            /* a float and an integer: the integer widens to the common
             * type, or __b32_dlt reads a missing second argument */
            Type *ct = (fp_is_double(n->lhs->ty) || fp_is_double(n->rhs->ty)) ? (Type *)ty_double : (Type *)ty_float;
            n->lhs = convert(n->lhs, ct);
            n->rhs = convert(n->rhs, ct);
        }
        l = n;
    }
}
static Node *parse_equality(void) {
    Node *l = parse_relational();
    for (;;) {
        int eq = tok_is(tok, "==");
        int ne = tok_is(tok, "!=");
        if (!eq && !ne)
            return l;
        Token *op = tok;
        l = require_value(l);
        advance();
        Node *r = require_value(parse_relational());
        require_scalar(l); /* an operator reads its operands as values */
        require_scalar(r);
        int lptr = is_pointer(l->ty), rptr = is_pointer(r->ty);
        if (lptr != rptr && !((lptr || rptr) && (zero_const(l) || zero_const(r))))
            error_at(op, "comparing a pointer with an integer");
        Node *n = bin_node(eq ? ND_EQ : ND_NE, l, r, op);
        if (is_integer(n->lhs->ty) && is_integer(n->rhs->ty)) {
            Type *ct = common_type(n->lhs->ty, n->rhs->ty);
            n->lhs = convert(n->lhs, ct);
            n->rhs = convert(n->rhs, ct);
        } else if (is_fp(n->lhs->ty) || is_fp(n->rhs->ty)) {
            /* as in parse_relational, widen the integer operand */
            Type *ct = (fp_is_double(n->lhs->ty) || fp_is_double(n->rhs->ty)) ? (Type *)ty_double : (Type *)ty_float;
            n->lhs = convert(n->lhs, ct);
            n->rhs = convert(n->rhs, ct);
        }
        l = n;
    }
}
static Node *parse_bitand(void) {
    return parse_binops(parse_equality, (Op[]){{"&", ND_BITAND, 0}}, 1);
}
static Node *parse_bitxor(void) {
    return parse_binops(parse_bitand, (Op[]){{"^", ND_BITXOR, 0}}, 1);
}
static Node *parse_bitor(void) {
    return parse_binops(parse_bitxor, (Op[]){{"|", ND_BITOR, 0}}, 1);
}
static Node *parse_logand(void) {
    return parse_binops(parse_bitor, (Op[]){{"&&", ND_LOGAND, 0}}, 1);
}
static Node *parse_logor(void) {
    return parse_binops(parse_logand, (Op[]){{"||", ND_LOGOR, 0}}, 1);
}

Node *parse_cond(void) {
    Node *c = parse_logor();
    if (tok_is(tok, "?")) {
        Token *qm = tok;
        advance();
        nest_push(qm, "conditional operator");
        Node *n = new_node(ND_COND);
        n->cond = require_value(c); /* the condition of ?: is a value */
        require_scalar(n->cond); /* and a struct value is not a condition */
        n->then = parse_expr();
        expect(":");
        n->els = parse_cond();
        nest_depth--; /* the right-nested ?: recurses here */
        /* C99 6.5.15: a void branch (the 'void' call, the cast to void) makes
         * the result void; the branches are evaluated for their side effects */
        if (n->then->ty == ty_void || n->els->ty == ty_void) {
            n->ty = ty_void;
            return n;
        }
        n->then = require_value(n->then);
        n->els = require_value(n->els);
        /* C99 6.5.15p5 -- an arithmetic type on either side: the usual
         * arithmetic conversions (a double on either side makes the result
         * double, a float otherwise) */
        if ((is_fp(n->then->ty) || is_fp(n->els->ty)) &&
            (is_integer(n->then->ty) || is_fp(n->then->ty)) &&
            (is_integer(n->els->ty) || is_fp(n->els->ty))) {
            Type *ct = (fp_is_double(n->then->ty) || fp_is_double(n->els->ty))
                           ? (Type *)ty_double
                           : ty_float;
            n->then = convert(n->then, ct);
            n->els = convert(n->els, ct);
            n->ty = ct;
            return n;
        }
        /* two integer branches: the common type (C99 6.5.15) */
        if (is_integer(n->then->ty) && is_integer(n->els->ty)) {
            Type *ct = common_type(n->then->ty, n->els->ty);
            n->then = convert(n->then, ct);
            n->els = convert(n->els, ct);
            n->ty = ct;
            return n;
        }
        if (is_pointer(n->then->ty) && is_pointer(n->els->ty) &&
            (unqualified(n->then->ty->base) == ty_void || unqualified(n->els->ty->base) == ty_void)) {
            n->ty = pointer_to(ty_void); /* one branch is a void * */
            return n;
        }
        /* a pointer and the null pointer constant 0: the pointer's type */
        if (is_pointer(n->then->ty) && is_integer(n->els->ty) && zero_const(n->els)) {
            n->ty = n->then->ty;
            return n;
        }
        if (is_pointer(n->els->ty) && is_integer(n->then->ty) && zero_const(n->then)) {
            n->ty = n->els->ty;
            return n;
        }
        if (is_pointer(n->then->ty) && is_pointer(n->els->ty) &&
            same_type(n->then->ty->base, n->els->ty->base)) {
            /* the pointees' unqualified types are the same: the result's
             * pointee has the union of the pointees' qualifiers */
            Type *b = n->then->ty->base;
            if (n->els->ty->base->is_const && !b->is_const)
                b = qualified(b, 1, b->is_volatile);
            if (n->els->ty->base->is_volatile && !b->is_volatile)
                b = qualified(b, b->is_const, 1);
            n->ty = pointer_to(b);
            return n;
        }
        if (!same_type(n->then->ty, n->els->ty))
            error_at(tok, "incompatible types in a conditional");
        n->ty = n->then->ty;
        return n;
    }
    return c;
}

/* The assignment operators; the compound ones carry their binary kind in op. */
static const struct {
    const char *s;
    NodeKind kind;
} assign_ops[] = {
    {"=", ND_ASSIGN}, {"+=", ND_ADD}, {"-=", ND_SUB}, {"*=", ND_MUL},
    {"/=", ND_DIV}, {"%=", ND_MOD}, {"<<=", ND_SHL}, {">>=", ND_SHR},
    {"&=", ND_BITAND}, {"^=", ND_BITXOR}, {"|=", ND_BITOR},
};

/* Right-associative; the value of an assignment is the value of its right side. */
Node *parse_assign(void) {
    Node *e = parse_cond();
    for (size_t i = 0; i < sizeof assign_ops / sizeof *assign_ops; i++) {
        if (!tok_is(tok, assign_ops[i].s))
            continue;
        if (!is_lvalue(e))
            error_at(tok, "not an lvalue");
        if (!is_modifiable(e)) /* at the operator, before the right side */
            error_at(tok, "assignment of read-only location");
        Token *op = tok;
        advance();
        Node *n = new_node(assign_ops[i].kind);
        n->lhs = e;
        n->tok = op;
        n->rhs = require_value(parse_assign());
        if (assign_ops[i].kind != ND_ASSIGN) {
            /* the compound op reads the lvalue and its right side */
            require_scalar(e);
            require_scalar(n->rhs);
            n->kind = ND_ASSIGN_OP;
            n->op = assign_ops[i].kind;
            switch (n->op) { /* the operand classes conv_bin refuses */
            case ND_MUL: case ND_DIV: case ND_MOD: case ND_SHL: case ND_SHR:
            case ND_BITAND: case ND_BITOR: case ND_BITXOR:
                if (is_pointer(e->ty) || is_pointer(n->rhs->ty))
                    error_at(op, "invalid operand");
                break;
            default: break;
            }
            if (is_pointer(e->ty)) {
                if (unqualified(e->ty->base) == ty_void)
                    error_at(op, "arithmetic on a 'void *'");
                if ((n->op != ND_ADD && n->op != ND_SUB) || !is_integer(n->rhs->ty))
                    error_at(op, "pointer arithmetic");
                n->rhs = scale_const(n->rhs, e->ty->base->size);
            } else if (is_integer(e->ty) && is_integer(n->rhs->ty))
                n->rhs = convert(n->rhs, common_type(e->ty, n->rhs->ty)); /* the op's type */
            else
                check_assignable(e->ty, n->rhs, n->rhs->tok, "an assignment");
        } else if (is_integer(e->ty) && is_integer(n->rhs->ty)) {
            Type *cty = e->ty;
            /* a bit-field's expression type is int, but a _Bool field
             * keeps only whether the value is zero: gcc stores 4294967296 into a
             * _Bool:1 field as 1, and converting to int first truncated it to 0.
             * A 32-bit right side gives the same 0/1 either way, so only the 64-bit
             * case takes the declared type (the rest of the asm stays as it was). */
            if (e->kind == ND_MEMBER && e->member->bit_width
                && e->member->ty->kind == TY_BOOL && n->rhs->ty->size == 8)
                cty = e->member->ty;
            n->rhs = convert(n->rhs, cty); /* the value becomes the lvalue's type */
        } else
            check_assignable(e->ty, n->rhs, n->rhs->tok, "an assignment");
        n->ty = unqualified(e->ty); /* the value is unqualified */
        return n;
    }
    return e;
}

Node *parse_expr(void) {
    Node *l = parse_assign();
    while (tok_is(tok, ",")) {
        advance();
        Node *n = new_node(ND_COMMA);
        n->lhs = decay(l); /* C99 6.5.17: only the last operand's value is used */
        n->rhs = decay(parse_assign());
        l = n;
    }
    if (l->kind == ND_COMMA) l->ty = l->rhs->ty; /* either operand may be void (C99 6.5.17) */
    return l;
}

/* Whether the expression has a value that can be known at compile time
 * (only numbers and the operators over them; names are not constant). */
int is_const(Node *n) {
    switch (n->kind) {
    case ND_NUM:
        return 1;
    case ND_ADD:
    case ND_SUB:
    case ND_MUL:
    case ND_DIV:
    case ND_MOD:
    case ND_SHL:
    case ND_SHR:
    case ND_BITAND:
    case ND_BITXOR:
    case ND_BITOR:
    case ND_EQ:
    case ND_NE:
    case ND_LT:
    case ND_LE:
    case ND_LOGAND:
    case ND_LOGOR:
        return is_const(n->lhs) && is_const(n->rhs);
    case ND_NEG:
    case ND_BITNOT:
    case ND_NOT:
    case ND_CAST: /* a cast is a constant expression when its operand is */
        return is_const(n->lhs) && (is_integer(n->ty) || is_pointer(n->ty) || is_fp(n->ty));
    case ND_COND:
        return is_const(n->cond) && is_const(n->then) && is_const(n->els);
    default:
        return 0;
    }
}

/* the value of an operand as a double. A float node's bits are the value's
 * bits rounded to float; an integer's convert per C11 6.3.1.4 (the runtime's
 * exact rules). */
static double fp_conv(Node *n) {
    double d;
    if (is_fp(n->ty)) {
        int64_t v = eval_const(n);
        if (n->ty->kind == TY_FLOAT) {
            uint32_t fb = (uint32_t)v;
            float f;
            memcpy(&f, &fb, 4);
            return (double)f;
        }
        memcpy(&d, &v, 8);
        return d;
    }
    int64_t iv = eval_const(n);
    return n->ty->is_unsigned ? (double)(uint64_t)iv : (double)iv;
}

/* a constant expression of floating type, evaluated
 * by the compiler itself -- its own double operators go through the exact
 * runtime, so the bits are the same here as on the model. Each operation
 * rounds once to the type of the operation (a float's, the low 32 bits); a
 * division by zero gives an infinity or a NaN, never an error. */
static int64_t eval_const_fp(Node *node) {
    double r;
    switch (node->kind) {
    case ND_NUM: /* the constant's double bits */
        r = 0.0;
        memcpy(&r, &node->val, 8);
        break;
    case ND_CAST: /* a conversion, and nothing else: + 0 would turn -0.0 into +0.0 */
        r = fp_conv(node->lhs);
        break;
    case ND_ADD:
        r = fp_conv(node->lhs) + fp_conv(node->rhs);
        break;
    case ND_SUB: r = fp_conv(node->lhs) - fp_conv(node->rhs); break;
    case ND_MUL: r = fp_conv(node->lhs) * fp_conv(node->rhs); break;
    case ND_DIV: r = fp_conv(node->lhs) / fp_conv(node->rhs); break;
    case ND_NEG: r = -fp_conv(node->lhs); break;
    case ND_COND:
        return eval_const(eval_const(node->cond) ? node->then : node->els);
    default:
        error_at(node->tok, "a constant expression is expected here");
    }
    if (node->ty->kind == TY_FLOAT) {
        float f = (float)r;
        uint32_t fb;
        memcpy(&fb, &f, 4);
        return (int64_t)fb;
    }
    uint64_t ub;
    memcpy(&ub, &r, 8);
    return (int64_t)ub;
}

/* an integer constant expression's value, kept to its type (C99
 * 6.6p3, 6.2.5p9): the low size bytes, sign-extended when the type is
 * signed. */
static int64_t const_wrap(int64_t v, Type *ty) {
    if (!is_integer(ty) || ty->size >= 8)
        return v;
    uint64_t m = (1ULL << (8 * ty->size)) - 1;
    uint64_t r = (uint64_t)v & m;
    if (!ty->is_unsigned && (r >> (8 * ty->size - 1)) & 1)
        r |= ~m;
    return (int64_t)r;
}

/* The value of a constant expression (an array size, a global initializer):
 * computed in 64 bits, integers, wraparound; the result is wrapped to
 * its type. */
int64_t eval_const(Node *node) {
    int64_t v;
    if (is_fp(node->ty)) /* the floating branch of the same evaluation */
        return eval_const_fp(node);
    switch (node->kind) {
    case ND_NUM:
        v = node->val;
        break;
    case ND_CAST: { /* a conversion keeps the low bytes of the target type,
                       * sign-extended back when the target is signed */
        uint64_t cv;
        if (is_fp(node->lhs->ty)) { /* C11 6.3.1.4 — the value, truncated to an integer;
                                       a _Bool is nonzero before the truncation (6.3.1.2) */
            double dv = fp_conv(node->lhs);
            if (node->ty->kind == TY_BOOL)
                cv = dv != 0.0;
            else if (node->ty->size >= 8 && node->ty->is_unsigned) { /* an unsigned
                64-bit target: not the saturating (int64_t) cast's 2^63 for 1e19. What
                gcc -m32's folder does: a negative value (NaN included) gives 0, one at
                or above 2^64 saturates to the maximum, the rest truncate exactly. */
                if (!(dv >= 0.0))
                    cv = 0;
                else if (dv >= 18446744073709551616.0) /* 2^64 */
                    cv = ~0ULL;
                else if (dv >= 9223372036854775808.0) { /* 2^63: exact below it */
                    cv = (1ULL << 63) + (uint64_t)(int64_t)(dv - 9223372036854775808.0);
                } else
                    cv = (uint64_t)(int64_t)dv;
            } else if (node->ty->size >= 8) { /* a signed 64-bit target clamps,
                as gcc -m32's folder does (1e19 and the double 2^63 from the literal
                9223372036854775807.0 give LLONG_MAX, -9.3e18 LLONG_MIN) */
                if (!(dv > -9223372036854775808.0 && dv < 9223372036854775808.0))
                    cv = dv >= 9223372036854775808.0 ? (1ULL << 63) - 1 : 1ULL << 63;
                else
                    cv = (uint64_t)(int64_t)dv;
            } else
                cv = (uint64_t)(int64_t)dv;
        } else
            cv = (uint64_t)eval_const(node->lhs);
        if (node->ty->kind == TY_BOOL) /* the target may be qualified */
            v = cv != 0;
        else {
            /* keep the low bytes of the target type, sign-extended when signed */
            uint64_t m = node->ty->size >= 8 ? ~0ULL : (1ULL << (8 * node->ty->size)) - 1;
            cv &= m;
            if (!node->ty->is_unsigned && (cv & (m + 1) / 2))
                cv |= ~m;
            v = (int64_t)cv;
        }
        break;
    }
    case ND_ADD: v = eval_const(node->lhs) + eval_const(node->rhs); break;
    case ND_SUB: v = eval_const(node->lhs) - eval_const(node->rhs); break;
    case ND_MUL: v = eval_const(node->lhs) * eval_const(node->rhs); break;
    case ND_DIV: {
        int64_t a = eval_const(node->lhs), b = eval_const(node->rhs);
        if (b == 0)
            error_at(node->tok, "division by zero in a constant expression");
        /* a narrow result divides in 32 bits -- the model's 64-bit
         * division is a runtime call, the 32-bit one a hardware instruction.
         * The operands fit the width by construction; b == -1 keeps the 64-bit
         * value when -a would overflow int32 (a % -1 is always 0). */
        if (node->ty->size <= 4) {
            if (node->ty->size == 4 && node->ty->is_unsigned)
                return (int64_t)((uint32_t)a / (uint32_t)b);
            if (b == -1)
                return -(int64_t)a;
            return (int64_t)((int32_t)a / (int32_t)b);
        }
        return node->ty->is_unsigned ? (int64_t)((uint64_t)a / (uint64_t)b) : a / b;
    }
    case ND_MOD: {
        int64_t a = eval_const(node->lhs), b = eval_const(node->rhs);
        if (b == 0)
            error_at(node->tok, "division by zero in a constant expression");
        if (node->ty->size <= 4) { /* as ND_DIV above */
            if (node->ty->size == 4 && node->ty->is_unsigned)
                return (int64_t)((uint32_t)a % (uint32_t)b);
            if (b == -1)
                return 0;
            return (int64_t)((int32_t)a % (int32_t)b);
        }
        return node->ty->is_unsigned ? (int64_t)((uint64_t)a % (uint64_t)b) : a % b;
    }
    case ND_SHL:
        v = (int64_t)((uint64_t)eval_const(node->lhs) << (uint64_t)eval_const(node->rhs));
        break;
    case ND_SHR: {
        int64_t a = eval_const(node->lhs);
        v = node->ty->is_unsigned ? (int64_t)((uint64_t)a >> (uint64_t)eval_const(node->rhs))
                                 : a >> (int)eval_const(node->rhs);
        break;
    }
    case ND_BITAND: v = eval_const(node->lhs) & eval_const(node->rhs); break;
    case ND_BITXOR: v = eval_const(node->lhs) ^ eval_const(node->rhs); break;
    case ND_BITOR: v = eval_const(node->lhs) | eval_const(node->rhs); break;
    case ND_NEG: v = -eval_const(node->lhs); break;
    case ND_BITNOT: v = ~eval_const(node->lhs); break;
    case ND_NOT:
        if (is_fp(node->lhs->ty)) /* the value is zero, NaN included (C11 6.5.15) */
            return fp_conv(node->lhs) == 0;
        v = !eval_const(node->lhs);
        break;
    case ND_EQ:
        if (is_fp(node->lhs->ty)) /* the operands' values, +-0 equal, a NaN never equal */
            return fp_conv(node->lhs) == fp_conv(node->rhs);
        v = eval_const(node->lhs) == eval_const(node->rhs);
        break;
    case ND_NE:
        if (is_fp(node->lhs->ty))
            return fp_conv(node->lhs) != fp_conv(node->rhs);
        v = eval_const(node->lhs) != eval_const(node->rhs);
        break;
    case ND_LT: {
        if (is_fp(node->lhs->ty)) /* return it — falling through let the integer
            comparison below overwrite the result (-2.0 < -1.0 gave 0; 6.5.8) */
            return fp_conv(node->lhs) < fp_conv(node->rhs);
        int64_t a = eval_const(node->lhs), b = eval_const(node->rhs);
        v = node->is_unsigned_cmp ? (uint64_t)a < (uint64_t)b : a < b;
        break;
    }
    case ND_LE: {
        if (is_fp(node->lhs->ty))
            return fp_conv(node->lhs) <= fp_conv(node->rhs);
        int64_t a = eval_const(node->lhs), b = eval_const(node->rhs);
        v = node->is_unsigned_cmp ? (uint64_t)a <= (uint64_t)b : a <= b;
        break;
    }
    case ND_LOGAND:
        if (is_fp(node->lhs->ty) || is_fp(node->rhs->ty)) /* a value other than +-0 */
            return fp_conv(node->lhs) != 0 && fp_conv(node->rhs) != 0;
        v = eval_const(node->lhs) && eval_const(node->rhs);
        break;
    case ND_LOGOR:
        if (is_fp(node->lhs->ty) || is_fp(node->rhs->ty))
            return fp_conv(node->lhs) != 0 || fp_conv(node->rhs) != 0;
        v = eval_const(node->lhs) || eval_const(node->rhs);
        break;
    case ND_COND:
        v = eval_const(node->cond) ? eval_const(node->then) : eval_const(node->els);
        break;
    default:
        error_at(node->tok, "a constant expression is expected here");
    }
    return const_wrap(v, node->ty); /* the result keeps its type */
}