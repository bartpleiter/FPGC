/* stmt.c: the statements: parse_stmt, parse_compound, and the loop count. */
#include <string.h>
#include "b32cc.h"
#include "parse.h"

static int loops; /* the number of enclosing while, do, and for */

/* The innermost enclosing switch, for case, default and break. */
static struct Switch {
    struct Switch *outer;
    Type *ty;   /* the switch's type: the condition's promotions */
    struct CRef *cases; /* the ND_CASE and ND_DEFAULT, in source order */
    struct CRef **tail;
    int has_default;
} *cur_switch;

/* A pointer to a goto node, kept apart from the statement list. */
struct GRef {
    Node *n;
    struct GRef *next;
};

/* The gotos of the function being parsed, in its own name space (C99 6.2.1);
 * checked when the function is done. */
static struct GRef *gotos, **gotos_tail;

void stmt_labels_reset(void) {
    if (curfunc)
        curfunc->labels = NULL;
    gotos = NULL;
    gotos_tail = &gotos;
}

static int label_eq(const struct Label *l, const Token *t) {
    return l->len == (int)t->len && !memcmp(l->name, t->loc, (size_t)l->len);
}

/* The end of the function: every goto's label must exist. */
void stmt_labels_check(Obj *f) {
    for (struct GRef *g = gotos; g; g = g->next) {
        Token *t = g->n->tok;
        int found = 0;
        for (struct Label *l = f->labels; l; l = l->next)
            if (label_eq(l, t))
                found = 1;
        if (!found)
            error_at(t, "label '%.*s' used but not defined", t->len, t->loc);
    }
}

/* The lowered block of the label (set by the lowering), or NULL. */
Block *label_block(Obj *f, const Token *t) {
    for (struct Label *l = f->labels; l; l = l->next)
        if (label_eq(l, t))
            return l->block;
    return NULL;
}

void label_set_block(Obj *f, const Token *t, Block *b) {
    for (struct Label *l = f->labels; l; l = l->next)
        if (label_eq(l, t))
            l->block = b;
}

/* the statement form of the attribute — an attribute
 * list followed by ';' is a statement, and only `fallthrough' (in either
 * spelling) is the one allowed there; everything else is refused by name. */
static Node *parse_attr_stmt(void) {
    Token *at = tok;
    advance(); /* the __attribute__ name */
    if (!tok_is(tok, "("))
        error_at(at, "expected '(' after __attribute__");
    advance();
    int inner = tok_is(tok, "(");
    if (inner)
        advance();
    for (;;) {
        if (tok->kind == TK_EOF)
            error_at(at, "unterminated __attribute__");
        if (tok_is(tok, ")"))
            break;
        Token *ntok = tok;
        const char *base = tok->loc;
        int bl = tok->len;
        if (bl > 4 && base[0] == '_' && base[1] == '_' &&
            base[bl - 2] == '_' && base[bl - 1] == '_') {
            base += 2;
            bl -= 4;
        }
        advance();
        if (tok_is(tok, "(")) { /* any arguments are skipped */
            advance();
            int d = 1;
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
        if (bl != 11 || memcmp(base, "fallthrough", 11))
            error_at(ntok, "attribute '%.*s' is not supported", bl, base);
        if (tok_is(tok, ","))
            continue;
        break;
    }
    expect(")");
    if (inner)
        expect(")");
    expect(";");
    return new_node(ND_NULL_STMT);
}

static int is_attr_stmt(void) { /* an attribute list may start a statement */
    return tok->kind == TK_IDENT && tok->len == 13 &&
           !memcmp(tok->loc, "__attribute__", 13);
}

/* only an attribute list followed directly by ';' is a
 * statement; otherwise the attributes start a declaration (an attribute
 * before `int x = 1;`).  Scans the list(s) without consuming anything. */
static int is_attr_stmt_at(const Token *t) {
    return t->kind == TK_IDENT && t->len == 13 &&
           !memcmp(t->loc, "__attribute__", 13);
}

static int attr_stmt_p(void) {
    Token *t = tok;
    for (;;) {
        if (!t || !tok_is(t->next, "("))
            return 0;
        t = t->next;
        int d = 0;
        for (;;) {
            if (!t)
                return 0;
            if (tok_is(t, "("))
                d++;
            else if (tok_is(t, ")") && !--d)
                break;
            t = t->next;
        }
        t = t->next; /* past the ')' that closed the list */
        if (!t)
            return 0;
        if (!is_attr_stmt_at(t))
            return tok_is(t, ";");
    }
}

static Node *parse_stmt(void) {
    if (tok->len == 1 && tok->loc[0] == ';')
        return (advance(), new_node(ND_NULL_STMT));
    if (is_attr_stmt())
        return parse_attr_stmt();
    if (tok_is(tok, "return")) {
        Token *t = tok;
        advance();
        Node *r = new_node(ND_RETURN);
        int returns_value = curfunc && curfunc->ty && curfunc->ty->base != ty_void;
        if (tok->len == 1 && tok->loc[0] == ';') {
            if (returns_value)
                error_at(t, "return without a value in an 'int' function");
        } else {
            r->lhs = require_value(parse_expr()); /* the value (arrays decay) */
            if (!returns_value)
                error_at(t, "return with a value in a 'void' function");
            check_assignable(curfunc->ty->base, r->lhs, r->lhs->tok, "a return");
            Type *rt = curfunc->ty->base;
            if (is_integer(rt) && is_integer(r->lhs->ty))
                r->lhs = convert(r->lhs, rt); /* the value is converted to the return type */
        }
        expect(";");
        return r;
    }
    if (tok->len == 1 && tok->loc[0] == '{')
        return parse_compound();
    if (tok_is(tok, "if")) {
        advance();
        Node *n = new_node(ND_IF);
        expect("(");
        n->cond = require_value(parse_expr()); /* a pointer may be a condition */
        require_scalar(n->cond);
        expect(")");
        n->then = parse_stmt();
        if (tok_is(tok, "else")) {
            advance();
            n->els = parse_stmt();
        }
        return n;
    }
    if (tok_is(tok, "while")) {
        advance();
        Node *n = new_node(ND_WHILE);
        expect("(");
        n->cond = require_value(parse_expr()); /* a pointer may be a condition */
        require_scalar(n->cond);
        expect(")");
        loops++;
        n->body = parse_stmt();
        loops--;
        return n;
    }
    if (tok_is(tok, "do")) {
        advance();
        Node *n = new_node(ND_DO);
        loops++;
        n->body = parse_stmt();
        loops--;
        expect("while");
        expect("(");
        n->cond = require_value(parse_expr()); /* a pointer may be a condition */
        require_scalar(n->cond);
        expect(")");
        expect(";");
        return n;
    }
    if (tok_is(tok, "for")) {
        advance();
        Node *n = new_node(ND_FOR);
        expect("(");
        int decl = is_decl_start(tok);
        if (decl) {
            /* a for declaration opens a scope around the loop, and its ';' is
             * the for's own */
            scope_push();
            /* a typedef or an empty declaration is not a statement: n->init
             * stays NULL */
            n->init = parse_declaration();
        } else {
            if (!(tok->len == 1 && tok->loc[0] == ';'))
                n->init = parse_expr();
            expect(";");
        }
        if (!(tok->len == 1 && tok->loc[0] == ';')) {
            n->cond = require_value(parse_expr()); /* a pointer may be a condition */
            require_scalar(n->cond);
        }
        expect(";");
        if (!(tok->len == 1 && tok->loc[0] == ')'))
            n->inc = parse_expr();
        expect(")");
        loops++;
        n->body = parse_stmt();
        loops--;
        if (decl)
            scope_pop();
        return n;
    }
    if (tok_is(tok, "break") || tok_is(tok, "continue")) {
        Token *t = tok;
        int isbreak = tok_is(tok, "break");
        advance();
        expect(";");
        if (isbreak ? !loops && !cur_switch : !loops)
            error_at(t, isbreak ? "break outside a loop" : "continue outside a loop");
        Node *n = new_node(isbreak ? ND_BREAK : ND_CONTINUE);
        n->tok = t;
        return n;
    }
    if (tok_is(tok, "switch")) {
        Token *t = tok;
        advance();
        Node *n = new_node(ND_SWITCH);
        n->tok = t;
        expect("(");
        Node *e = require_value(parse_expr());
        if (!is_integer(e->ty))
            error_at(t, "switch quantity is not an integer");
        Type *st = promote(e->ty);
        n->cond = convert(e, st);
        expect(")");
        struct Switch *sw = xcalloc(1, sizeof *sw);
        sw->outer = cur_switch;
        sw->ty = st;
        sw->tail = &sw->cases;
        cur_switch = sw;
        n->body = parse_stmt();
        cur_switch = sw->outer;
        n->args = (Node *)sw->cases; /* the cases, in source order */
        return n;
    }
    if (tok_is(tok, "case") || tok_is(tok, "default")) {
        Token *t = tok;
        int isdef = tok_is(tok, "default");
        if (!cur_switch)
            error_at(t, isdef ? "'default' not in a switch statement" : "'case' not in a switch statement");
        Node *n = new_node(isdef ? ND_DEFAULT : ND_CASE);
        n->tok = t;
        advance();
        if (isdef) {
            if (cur_switch->has_default)
                error_at(t, "multiple default labels in one switch");
            cur_switch->has_default = 1;
        } else {
            Node *e = parse_expr();
            if (!is_const(e) || !is_integer(e->ty))
                error_at(e->tok, "case label is not constant");
            n->val = eval_const(e);
            /* converted to the switch's type, for the compare and the duplicates */
            Type *st = cur_switch->ty;
            /* C99 6.8.4.2p2: the value converts to the switch's type; a type
             * of 8 bytes keeps all 64 bits, no mask */
            if (st->is_unsigned && st->size < 8)
                n->val &= st->size == 1 ? 0xFF : st->size == 2 ? 0xFFFF : 0xFFFFFFFF;
            else if (st->size < 4) {
                int sh = (4 - st->size) * 8;
                n->val = ((int32_t)n->val << sh) >> sh;
            } else if (st->size == 4) /* a signed int switch wraps its case values
                too, so 0x100000003LL becomes 3 - a duplicate of case 3 */
                n->val = (int32_t)n->val;
            for (struct CRef *c = cur_switch->cases; c; c = c->next)
                if (c->n->kind == ND_CASE && c->n->val == n->val)
                    error_at(t, "duplicate case value");
        }
        expect(":");
        /* the label joins the list before its statement parses, so
         * `case 1: case 1:` sees the first label (C99 6.8.4.2p3) */
        struct CRef *cr = xcalloc(1, sizeof *cr);
        cr->n = n;
        *cur_switch->tail = cr;
        cur_switch->tail = &cr->next;
        n->body = parse_stmt();
        return n;
    }
    if (tok_is(tok, "goto")) {
        advance();
        if (tok->kind != TK_IDENT)
            error_at(tok, "goto needs a label");
        Node *n = new_node(ND_GOTO);
        n->tok = tok;
        advance();
        expect(";");
        struct GRef *gr = xcalloc(1, sizeof *gr);
        gr->n = n;
        *gotos_tail = gr;
        gotos_tail = &gr->next;
        return n;
    }
    if (tok->kind == TK_IDENT && tok->next && tok_is(tok->next, ":")) { /* a label */
        Token *t = tok;
        for (struct Label *l = curfunc->labels; l; l = l->next)
            if (label_eq(l, t))
                error_at(t, "duplicate label '%.*s'", t->len, t->loc);
        struct Label *l = xcalloc(1, sizeof *l);
        l->name = xstrndup(t->loc, (size_t)t->len);
        l->len = (int)t->len;
        l->tok = t;
        l->next = curfunc->labels;
        curfunc->labels = l;
        advance(); /* the name */
        expect(":");
        parse_attrs(); /* an attribute on a label does nothing */
        if (tok->len == 1 && tok->loc[0] == '}')
            error_at(t, "label at end of compound statement");
        Node *n = new_node(ND_LABEL);
        n->tok = t;
        n->body = parse_stmt();
        return n;
    }
    if (tok->kind == TK_KEYWORD && !tok_is(tok, "sizeof")) /* sizeof starts an expression statement */
        name_not_supported(tok);
    Node *n = new_node(ND_EXPR_STMT);
    n->lhs = parse_expr();
    expect(";");
    return n;
}

Node *parse_compound(void) {
    Node *b = new_node(ND_BLOCK);
    expect("{");
    nest_push(tok, "block");
    scope_push();
    Node **tail = &b->body;
    while (!(tok->len == 1 && tok->loc[0] == '}')) {
        if (tok->kind == TK_EOF)
            error_at(tok, "unterminated block");
        int label = tok->kind == TK_IDENT && tok->next && tok_is(tok->next, ":");
        if (!label && is_attr_stmt() && attr_stmt_p()) {
            /* the attribute statement, not a declaration's attributes */
            Node *st = parse_attr_stmt();
            *tail = st;
            tail = &st->next;
            continue;
        }
        if (!label && is_decl_start(tok)) {
            Node *d = parse_declaration();
            if (d) { /* a typedef or an empty declaration is not a statement */
                *tail = d;
                while (*tail)
                    tail = &(*tail)->next;
            }
            continue;
        }
        Node *st = parse_stmt();
        *tail = st;
        tail = &st->next;
    }
    advance(); /* } */
    nest_depth--;
    scope_pop();
    return b;
}
