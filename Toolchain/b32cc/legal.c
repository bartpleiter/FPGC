/* legal.c: legalization.
 * One pass between lowering and emit: each wide (64-bit) virtual register gets
 * two new narrow registers, lo and hi, and every instruction with a wide
 * register is replaced, in place and in order, by the table's narrow sequence.
 * A wide parameter becomes two parameters, lo then hi. After it, no wide
 * register is named, as the back end requires. */
#include "b32cc.h"
#include <stdlib.h>
#include <string.h>

static IrFunc *lf; /* the function being legalized */
static int *llo, *lhi; /* the lo and hi 32-bit register of each wide one */

struct Seq { /* the narrow sequence being built, in the current block's order */
    IrInst *first, *last;
};
static struct Seq seq;

static int is_wide(int v) {
    return v >= 0 && v < lf->nvregs && lf->wide && lf->wide[v];
}

static int LO(int w) {
    return llo[w];
}
static int HI(int w) {
    return lhi[w];
}

/* The table's t*: a new narrow register. */
static int nreg(void) {
    return ir_new_vreg(lf);
}

/* One narrow instruction, appended to the sequence. */
static IrInst *e1(IrOp op) {
    IrInst *i = xcalloc(1, sizeof *i);
    i->op = op;
    i->d = i->a = i->b = i->d2 = -1;
    if (seq.last)
        seq.last->next = i;
    else
        seq.first = i;
    seq.last = i;
    return i;
}

/* d = op a (c31 for sext64; an IR_CONST 0 is c0 of the same width, a word). */
static IrInst *un(IrOp op, int d, int a) {
    IrInst *i = e1(op);
    i->d = d;
    i->a = a;
    return i;
}

static IrInst *bin(IrOp op, int d, int a, int b) {
    IrInst *i = e1(op);
    i->d = d;
    i->a = a;
    i->b = b;
    return i;
}

static int tmp(IrOp op, int a, int b) {
    return bin(op, nreg(), a, b)->d;
}

/* c0 of the table: the IR_CONST 0, as a narrow word. */
static int c0(void) {
    IrInst *i = e1(IR_CONST);
    i->d = nreg();
    i->imm = 0;
    return i->d;
}

/* `w = const K`. */
static void lw_const(IrInst *i) {
    un(IR_CONST, LO(i->d), -1)->imm = (int64_t)(uint32_t)i->imm;
    un(IR_CONST, HI(i->d), -1)->imm = (int64_t)(uint32_t)(i->imm >> 32);
}

/* `w = copy a`. */
static void lw_copy(IrInst *i) {
    un(IR_COPY, LO(i->d), LO(i->a));
    un(IR_COPY, HI(i->d), HI(i->a));
}

/* `w = load8 [p+K]`: the two 32-bit loads keep the sign (the high word of a
 * signed value is its upper half, already in place). */
static void lw_load(IrInst *i) {
    int off = (int)i->imm;
    IrInst *a = e1(IR_LOAD), *b = e1(IR_LOAD);
    for (int k = 0; k < 2; k++) {
        IrInst *l = k ? b : a;
        l->d = k ? HI(i->d) : LO(i->d);
        l->a = i->a;
        l->size = 4;
        l->imm = off + 4 * k;
        l->is_signed = i->is_signed;
        l->is_volatile = i->is_volatile;
    }
}

/* `store8 [p+K] a`. */
static void lw_store(IrInst *i) {
    int off = (int)i->imm;
    for (int k = 0; k < 2; k++) {
        IrInst *l = e1(IR_STORE);
        l->a = i->a;
        l->b = k ? HI(i->b) : LO(i->b);
        l->size = 4;
        l->imm = off + 4 * k;
        l->is_volatile = i->is_volatile;
    }
}

/* `w = add a b`: the carry is the low word wrapping past the low of a. */
static void lw_add(IrInst *i) {
    IrInst *l = bin(IR_ADD, LO(i->d), LO(i->a), LO(i->b));
    int t1 = tmp(IR_LTU, l->d, LO(i->a));
    int t2 = tmp(IR_ADD, HI(i->a), HI(i->b));
    bin(IR_ADD, HI(i->d), t2, t1);
}

/* `w = sub a b`: the borrow is the low of a under the low of b. */
static void lw_sub(IrInst *i) {
    bin(IR_SUB, LO(i->d), LO(i->a), LO(i->b));
    int t1 = tmp(IR_LTU, LO(i->a), LO(i->b));
    int t2 = tmp(IR_SUB, HI(i->a), HI(i->b));
    bin(IR_SUB, HI(i->d), t2, t1);
}

/* `w = and/or/xor a b`: the operation on the low words, and on the high words. */
static void lw_3way(IrInst *i) {
    bin(i->op, LO(i->d), LO(i->a), LO(i->b));
    bin(i->op, HI(i->d), HI(i->a), HI(i->b));
}



/* `w = mul a b`: the low of the low, the high halves, and the carry. */
static void lw_mul(IrInst *i) {
    bin(IR_MUL, LO(i->d), LO(i->a), LO(i->b));
    int t1 = tmp(IR_MULHU, LO(i->a), LO(i->b));
    int t2 = tmp(IR_MUL, LO(i->a), HI(i->b));
    int t3 = tmp(IR_MUL, HI(i->a), LO(i->b));
    int t4 = tmp(IR_ADD, t1, t2);
    bin(IR_ADD, HI(i->d), t4, t3);
}

/* cN of the table: a new narrow register, const N. */
static int cst(int v) {
    IrInst *c = e1(IR_CONST);
    c->d = nreg();
    c->imm = v;
    return c->d;
}

/* mask(n) of the shift tables: sub c0 (and (shr n c5) c1). */
static int lmask(int n) {
    int t1 = tmp(IR_SHR, n, cst(5));
    int t2 = tmp(IR_AND, t1, cst(1));
    return tmp(IR_SUB, c0(), t2);
}

/* `w = shl a n`: the table of "the shifts"; n is the shift amount, 32 bits. */
static void lw_shl(IrInst *i) {
    int n = i->b;
    int k = tmp(IR_AND, n, cst(31));
    int m = lmask(n);
    int B = tmp(IR_SHL, LO(i->a), k);
    int t1 = tmp(IR_SHL, HI(i->a), k);
    int t2 = tmp(IR_SHR, LO(i->a), cst(1));
    int t3 = tmp(IR_SUB, cst(31), k);
    int t4 = tmp(IR_SHR, t2, t3);
    int A = tmp(IR_OR, t1, t4);
    int t5 = un(IR_NOT, nreg(), m)->d;
    int t6 = tmp(IR_AND, A, t5);
    int t7 = tmp(IR_AND, B, m);
    bin(IR_OR, HI(i->d), t6, t7);
    bin(IR_AND, LO(i->d), B, t5);
}

/* `w = shr a n`: the table's unsigned shift; the amount is n. */
static void lw_shr(IrInst *i) {
    int n = i->b;
    int k = tmp(IR_AND, n, cst(31));
    int m = lmask(n);
    int B = tmp(IR_SHR, HI(i->a), k);
    int t1 = tmp(IR_SHR, LO(i->a), k);
    int t2 = tmp(IR_SHL, HI(i->a), cst(1));
    int t3 = tmp(IR_SUB, cst(31), k);
    int t4 = tmp(IR_SHL, t2, t3);
    int A = tmp(IR_OR, t1, t4);
    int t5 = un(IR_NOT, nreg(), m)->d;
    int t6 = tmp(IR_AND, A, t5);
    int t7 = tmp(IR_AND, B, m);
    bin(IR_OR, LO(i->d), t6, t7);
    bin(IR_AND, HI(i->d), B, t5);
}

/* `w = sar a n`: the table's signed shift; the high word is the sign, replicated. */
static void lw_sar(IrInst *i) {
    int n = i->b;
    int k = tmp(IR_AND, n, cst(31));
    int m = lmask(n);
    int B = tmp(IR_SAR, HI(i->a), k);
    int t1 = tmp(IR_SHR, LO(i->a), k);
    int t2 = tmp(IR_SHL, HI(i->a), cst(1));
    int t3 = tmp(IR_SUB, cst(31), k);
    int t4 = tmp(IR_SHL, t2, t3);
    int A = tmp(IR_OR, t1, t4);
    int t5 = un(IR_NOT, nreg(), m)->d;
    int t6 = tmp(IR_AND, A, t5);
    int t7 = tmp(IR_AND, B, m);
    int S = tmp(IR_SAR, HI(i->a), cst(31));
    int t8 = tmp(IR_AND, B, t5);
    int t9 = tmp(IR_AND, S, m);
    bin(IR_OR, LO(i->d), t6, t7);
    bin(IR_OR, HI(i->d), t8, t9);
}

/* `w = not a`. */
static void lw_not(IrInst *i) {
    un(IR_NOT, LO(i->d), LO(i->a));
    un(IR_NOT, HI(i->d), HI(i->a));
}

/* `w = neg a`. */
static void lw_neg(IrInst *i) {
    int z = c0();
    bin(IR_SUB, LO(i->d), z, LO(i->a));
    int t1 = tmp(IR_NE, LO(i->a), z);
    int t2 = tmp(IR_SUB, z, HI(i->a));
    bin(IR_SUB, HI(i->d), t2, t1);
}

static void lw_call(IrInst *i); /* the call's rule, below */

/* `w = divs/divu/mods/modu a b`: the runtime's 64-bit function of the same kind;
 * the call's rule then splits the wide arguments and result. */
static const char *div_name(IrOp op) {
    if (op == IR_DIVS)
        return "__b32_divdi3";
    if (op == IR_DIVU)
        return "__b32_udivdi3";
    if (op == IR_MODS)
        return "__b32_moddi3";
    return "__b32_umoddi3";
}

static void lw_div(IrInst *i) {
    IrInst *c = e1(IR_CALL);
    c->d = i->d; /* wide: d = lo, d2 = hi, as the call's rule sets them */
    c->sym = div_name(i->op);
    c->nargs = 2;
    c->args = xcalloc(2, sizeof *c->args);
    c->args[0] = i->a;
    c->args[1] = i->b;
    lw_call(c);
}

/* `d = eq a b` / `ne`: equal iff the two xors are 0. */
static void lw_eq(IrInst *i) {
    int t1 = tmp(IR_XOR, LO(i->a), LO(i->b));
    int t2 = tmp(IR_XOR, HI(i->a), HI(i->b));
    int t3 = tmp(IR_OR, t1, t2);
    bin(i->op, i->d, t3, c0());
}

/* `d = lts/les/ltu/leu a b`: compare the high words, then the low ones. */
static void lw_cmp(IrInst *i) {
    IrOp hi_op = (i->op == IR_LTS || i->op == IR_LES) ? IR_LTS : IR_LTU; /* the high words decide, signed or unsigned */
    IrOp lo_op = i->op == IR_LES || i->op == IR_LEU ? IR_LEU : IR_LTU;
    int t1 = tmp(hi_op, HI(i->a), HI(i->b));
    int t2 = tmp(IR_EQ, HI(i->a), HI(i->b));
    int t3 = tmp(lo_op, LO(i->a), LO(i->b));
    int t4 = tmp(IR_AND, t2, t3);
    bin(IR_OR, i->d, t1, t4);
}

/* `w = sext64 a`: the high word is the sign, replicated. */
static void lw_sext64(IrInst *i) {
    un(IR_COPY, LO(i->d), i->a);
    IrInst *c = e1(IR_CONST);
    c->d = nreg();
    c->imm = 31; /* c31 */
    bin(IR_SAR, HI(i->d), i->a, c->d);
}

/* `w = zext64 a`. */
static void lw_zext64(IrInst *i) {
    un(IR_COPY, LO(i->d), i->a);
    un(IR_CONST, HI(i->d), -1); /* 0 */
}

/* `d = trunc64 a`: the low word. */
static void lw_trunc64(IrInst *i) {
    un(IR_COPY, i->d, LO(i->a));
}

/* `w = call f(...)`: each wide argument becomes two arguments, lo then hi;
 * the result is d = lo and d2 = hi (-1 when the result is not 64 bits).
 * The instruction is kept, with the new arguments. */
static void lw_call(IrInst *i) {
    int *args = xcalloc((size_t)(2 * i->nargs + 1), sizeof *args);
    int n = 0;
    for (int k = 0; k < i->nargs; k++)
        if (is_wide(i->args[k])) {
            args[n++] = LO(i->args[k]);
            args[n++] = HI(i->args[k]);
        } else
            args[n++] = i->args[k];
    i->args = args;
    i->nargs = n;
    if (is_wide(i->d)) {
        i->d2 = HI(i->d);
        i->d = LO(i->d);
    }
}

/* `ret a`: ret lo(a), with d2 = hi(a) (emit puts it into r2). */
static void lw_ret(IrInst *i) {
    if (is_wide(i->a)) {
        i->d2 = HI(i->a);
        i->a = LO(i->a);
    }
}

/* lowering made every 64-bit arithmetic op a call; a wide register on any other op is a bug. */
static const char *op_name(IrOp op) {
    (void)op;
    return "64-bit";
}

/* Replace i by its narrow sequence in seq, or keep i (calls, returns);
 * 1 means keep, 0 means the sequence replaces it. */
static int rewrite(IrInst *i) {
    switch (i->op) {
    case IR_CONST: lw_const(i); return 0;
    case IR_COPY: lw_copy(i); return 0;
    case IR_LOAD: lw_load(i); return 0;
    case IR_STORE: lw_store(i); return 0;
    case IR_ADD: lw_add(i); return 0;
    case IR_SUB: lw_sub(i); return 0;
    case IR_MUL: lw_mul(i); return 0;
    case IR_DIVS: case IR_DIVU: case IR_MODS: case IR_MODU: lw_div(i); return 0;
    case IR_AND: case IR_OR: case IR_XOR: lw_3way(i); return 0;
    case IR_SHL: lw_shl(i); return 0;
    case IR_SHR: lw_shr(i); return 0;
    case IR_SAR: lw_sar(i); return 0;
    case IR_NOT: lw_not(i); return 0;
    case IR_NEG: lw_neg(i); return 0;
    case IR_EQ: case IR_NE: lw_eq(i); return 0;
    case IR_LTS: case IR_LES: case IR_LTU: case IR_LEU: lw_cmp(i); return 0;
    case IR_SEXT64: lw_sext64(i); return 0;
    case IR_ZEXT64: lw_zext64(i); return 0;
    case IR_TRUNC64: lw_trunc64(i); return 0;
    case IR_CALL: case IR_CALLI: lw_call(i); return 1;
    case IR_RET: lw_ret(i); return 1;
    default:
        fatal("64-bit %s is not supported yet", op_name(i->op));
    }
}

static int has_wide(IrInst *i) {
    if (is_wide(i->d) || is_wide(i->a) || is_wide(i->b) || is_wide(i->d2))
        return 1;
    for (int k = 0; k < i->nargs; k++)
        if (is_wide(i->args[k]))
            return 1;
    return 0;
}

static void legalize_func(IrFunc *f) {
    lf = f;
    /* one entry per virtual register (a big program can exceed any fixed size) */
    int *lo = xcalloc(f->nvregs ? f->nvregs : 1, sizeof *lo);
    int *hi = xcalloc(f->nvregs ? f->nvregs : 1, sizeof *hi);
    for (int v = 0; v < f->nvregs; v++) {
        lo[v] = hi[v] = -1;
    }
    for (int v = 0; v < f->nvregs; v++)
        if (f->wide && f->wide[v]) {
            lo[v] = ir_new_vreg(f);
            hi[v] = ir_new_vreg(f);
        }
    llo = lo;
    lhi = hi;
    for (Block *b = f->blocks; b; b = b->next) {
        seq.first = seq.last = NULL;
        for (IrInst *i = b->first; i;) {
            IrInst *next = i->next;
            int keep = has_wide(i) ? rewrite(i) : 1;
            if (keep) {
                if (seq.last)
                    seq.last->next = i;
                else
                    seq.first = i;
                i->next = NULL;
                seq.last = i;
            }
            i = next;
        }
        b->first = seq.first;
        b->last = seq.last;
    }
    /* A wide parameter: two parameters, lo then hi. */
    for (int p = 0; p < f->nparams; p++)
        if (is_wide(f->params[p])) {
            int w = f->params[p];
            f->params = realloc(f->params, (size_t)(f->nparams + 1) * sizeof *f->params);
            for (int k = f->nparams; k > p; k--)
                f->params[k] = f->params[k - 1];
            f->params[p] = lo[w];
            f->params[p + 1] = hi[w];
            f->nparams++;
        }
}

void legalize(IrProgram *prog) {
    for (IrFunc *f = prog->funcs; f; f = f->next)
        legalize_func(f);
    for (IrFunc *f = prog->funcs; f; f = f->next) {
        lf = f;
        for (Block *b = f->blocks; b; b = b->next)
            for (IrInst *i = b->first; i; i = i->next)
                if (has_wide(i)) {
                    fatal("a wide register is left after legalize");
                }
        for (int p = 0; p < f->nparams; p++)
            if (is_wide(f->params[p]))
                fatal("a wide parameter is left after legalize");
        free(f->wide);
        f->wide = NULL;
        f->cwide = 0; /* the capacity goes with it */
    }
}
