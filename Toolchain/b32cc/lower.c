/* lower.c: from the parse tree to the IR.
 * One pass: each statement and expression is lowered into the current block.
 * Short-circuit and ?: need extra blocks; after a terminator a new block starts. */
#include "b32cc.h"
#include "parse.h" /* has_vla_dim */
#include <string.h>

static IrProgram *prog;
static IrFunc *curf; /* the function being lowered */
static Obj *curobj;  /* its Obj, for the labels */
static Block *cur;   /* the current block of that function */
/* A goto's target is filled in after the whole body is lowered, so a goto
 * may jump to a label that appears later in the source. */
struct PGoto {
    IrInst *jmp;
    Token *tok;
    struct VScope *vs; /* the VLA scopes active at the goto */
    struct PGoto *next;
};
static struct PGoto *pgotos;
/* where each label sits, for a goto that leaves a VLA's scope */
struct LabelVla {
    Token *tok;
    int depth, line, col; /* the column too: same line is not "before" */
    struct LabelVla *next;
};
static struct LabelVla *lvlas;
/* the active VLA scopes, innermost first. The first VLA declaration in a
 * statement list saves sp; leaving the list (falling through, break, continue)
 * restores sp past the VLAs declared in it. */
struct VScope {
    struct VScope *next;
    Node *blk;   /* the statement list the scope was born in */
    int depth;   /* the statement list's lexical depth */
    int line;    /* the declaration's source line */
    int col;     /* its column, for same-line jumps */
    int nop;     /* a VLA typedef's scope: no storage, exists for the checks only */
    int slot;    /* hidden slot: sp before the list's first VLA */
    struct VScope *allnext; /* the function's scopes, every one, in order */
};
static struct VScope *vscopes;
static struct VScope *allvscopes; /* all of the function's VLA scopes, for the
                                   * "jump into the scope" checks of 6.8.6.1p1 and 6.8.4.2p2 */
static Node *vcurblk; /* the statement list being lowered */
static int vdepth;    /* its lexical depth */
static int ret_slot; /* the hidden first parameter's slot (the return address) */
static const Type *curret; /* the function's return type (a value's width) */

static IrInst *em(IrOp op) {
    if (cur->last && ir_is_terminator(cur->last->op))
        cur = ir_new_block(curf);
    return ir_emit(cur, op);
}

/* a block moves to the end of the function's list when code starts
 * going into it, so the blocks follow the source. Nothing when b is the
 * last block already. Returns b, so it reads as `cur = place(X);`. */
static Block *place(Block *b) {
    if (b == curf->last_block)
        return b;
    /* unlink through b->prev instead of scanning from the head: the
     * scan made a long if/else chain O(blocks^2) (each place walked the list) */
    if (b->prev)
        b->prev->next = b->next;
    else
        curf->blocks = b->next;
    if (b->next)
        b->next->prev = b->prev;
    b->prev = curf->last_block;
    curf->last_block->next = b;
    curf->last_block = b;
    b->next = NULL;
    return b;
}

static int gen(Node *e);
static int gen_const(int v);
static int gen_load(int a, Type *ty, int vol);
static void gen_store(int a, int v, Type *ty);
static void gen_init_tree(int a, Initializer *in);
static int lvalue_vol(Node *n);
static int is_ll(const Type *ty);
static int new_dreg(const Type *ty);
static int gen_const_t(int64_t v, const Type *ty);
static int gen_zero(const Type *ty);
static int to_cond(int v, const Type *ty);

static int field_reduce(int v, int W, const Type *ty);

static int gen_un(Node *n, IrOp op) {
    int a = gen(n->lhs);
    IrInst *i = em(op);
    i->d = new_dreg(n->ty); /* 64-bit for long long */
    i->a = a;
    int W = 0; /* ~ and - of a field of an 8-byte declared type: the
        result is reduced to the field width as in a binary operation */
    if ((op == IR_NOT || op == IR_NEG) && n->lhs->kind == ND_MEMBER &&
        n->lhs->member && n->lhs->member->bit_width &&
        n->lhs->member->ty->size == 8)
        W = n->lhs->member->bit_width;
    return field_reduce(i->d, W, n->ty);
}

/* gcc reduces the result of an operation on a bit-field operand to the
 * field width W (pr32244-1); a signed field keeps its sign, so the W
 * low bits are sign-extended from bit W-1. Returns the reduced value. */
static int field_reduce(int v, int W, const Type *ty) {
    if (W < 32 || W >= 64 || !is_ll(ty) || !is_integer(ty))
        return v;
    if (ty->is_unsigned) {
        int m = gen_const_t((int64_t)(((uint64_t)1 << W) - 1), ty_llong);
        IrInst *t = em(IR_AND);
        t->d = new_dreg(ty_llong);
        t->a = v;
        t->b = m;
        return t->d;
    }
    int c = 64 - W;
    int u = ir_new_vreg64(curf);
    int cs = gen_const(c); /* narrow: legal shifts the word pair by it */
    IrInst *t = em(IR_SHL); /* (v << (64-W)) >>s (64-W) */
    t->d = u;
    t->a = v;
    t->b = cs;
    t = em(IR_SAR);
    t->d = new_dreg(ty_llong);
    t->a = u;
    t->b = cs;
    return t->d;
}

static int gen_fp_bin(Node *n);
static int cast_to(int v, const Type *from, const Type *to);
static int gen_bin(Node *n, IrOp op) {
    if (is_fp(n->lhs->ty) || is_fp(n->rhs->ty)) /* dispatches by kind */
        return gen_fp_bin(n);
    int a = gen(n->lhs), b = gen(n->rhs);
    if ((op == IR_SHL || op == IR_SHR || op == IR_SAR) && is_ll(n->rhs->ty)) {
        /* the shift count is converted to int (C99 6.5.7); the value keeps its width */
        IrInst *t = em(IR_TRUNC64);
        t->d = ir_new_vreg(curf);
        t->a = b;
        b = t->d;
    }
    if (op != IR_SHL && op != IR_SHR && op != IR_SAR && op != IR_NEG &&
        op != IR_NOT && a >= 0 && b >= 0 && curf->wide[a] !=
        curf->wide[b]) { /* one side is
        a 64-bit register and the other narrow: widen the narrow one, else
        legal.c's word-pair rewrites take LO/HI of a narrow register (-1) */
        int aw = curf->wide[a] && a >= 0;
        const Type *from = aw ? n->rhs->ty : n->lhs->ty; /* the narrow side's type */
        IrInst *w = em(from->is_unsigned ? IR_ZEXT64 : IR_SEXT64); /* the source
        is the narrow register: legal's sext64/zext64 copy it into the low word */
        w->d = ir_new_vreg64(curf);
        w->a = aw ? b : a; /* the narrow side's register is the source */
        if (aw)
            b = w->d; /* the wide side was a, so b takes the widened value */
        else
            a = w->d;
    }
    if (a >= 0 && b >= 0 && curf->wide[a] && curf->wide[b] && !is_ll(n->ty) &&
        op != IR_EQ && op != IR_NE && op != IR_LTU && op != IR_LTS &&
        op != IR_LEU && op != IR_LES) { /* a promoted read of a
        64-bit-unit field: the value fits the promoted class, so the operation
        happens in that class. Truncate both wide operands to it, else the op
        has a narrow dest with wide operands and legal.c drops the definition
        (bf-sign-2). Comparisons keep full-width operands */
        IrInst *t1 = em(IR_TRUNC64);
        t1->d = ir_new_vreg(curf);
        t1->a = a;
        a = t1->d;
        IrInst *t2 = em(IR_TRUNC64);
        t2->d = ir_new_vreg(curf);
        t2->a = b;
        b = t2->d;
    }
    if ((op == IR_SHL || op == IR_SHR || op == IR_SAR) && a >= 0 && b >= 0 &&
        !is_ll(n->ty) && (curf->wide[a] || curf->wide[b])) { /* a promoted
        read of an 8-byte-unit field whose width is under 32 (int promotion):
        the source register is wide but the dest is narrow, and legal.c drops
        the definition of such a shift (bf_ll31_sar), so truncate the wide side
        to the promoted class. Shifts are not made wide calls, so the sides can be mixed */
        if (curf->wide[a]) {
            IrInst *t1 = em(IR_TRUNC64);
            t1->d = ir_new_vreg(curf);
            t1->a = a;
            a = t1->d;
        }
        if (curf->wide[b]) {
            IrInst *t2 = em(IR_TRUNC64);
            t2->d = ir_new_vreg(curf);
            t2->a = b;
            b = t2->d;
        }
    }
    IrInst *i = em(op);
    i->d = new_dreg(n->ty); /* narrow for the comparisons */
    i->a = a;
    i->b = b;
    int W = 0; /* gcc reduces the result of an operation on bit-field
        operands to the field width (pr32244-1: x.b:40 << 32 is 0; bitfld-3:
        u33*u33 is 0, u33*u41 is 2^40); a shift takes the left's width */
    if (op != IR_EQ && op != IR_NE && op != IR_LTU && op != IR_LTS &&
        op != IR_LEU && op != IR_LES && !is_fp(n->lhs->ty) &&
        !is_fp(n->rhs->ty)) {
        /* only fields of an 8-byte declared type: an int-class field
           (unsigned:5) promotes to int and does not wrap */
        int wl = n->lhs->kind == ND_MEMBER && n->lhs->member &&
                 n->lhs->member->bit_width &&
                 n->lhs->member->ty->size == 8 ? n->lhs->member->bit_width : 0;
        int wr = n->rhs->kind == ND_MEMBER && n->rhs->member &&
                 n->rhs->member->bit_width &&
                 n->rhs->member->ty->size == 8 ? n->rhs->member->bit_width : 0;
        /* a non-shift op reduces only when both operands are fields of
        an 8-byte type (s.a + s.b, s.a * s.a); a field and a
        full value compute in the promoted type, as gcc and C99 do for a signed
        field (s.c + 1000000000000 on a 40-bit field is
        999999987655, not the 40-bit reduced -99511640121) */
        W = op == IR_SHL || op == IR_SHR || op == IR_SAR ? wl
            : (wl && wr ? (wl > wr ? wl : wr) : 0);
    }
    /* no mask for a promoted 8-byte-unit field (narrow n->ty): the
    operation wraps in the promoted class, not to the field width (bf-sign-2)
    */
    /* a signed field keeps its sign (s.c:40 = -1, s.c >> 3 is -1) */
    return field_reduce(i->d, W, n->ty);
}

/* the integer type of 8 bytes (long long). a double, too. */
static int is_ll(const Type *ty) {
    return fp_is_double(ty) || (is_integer(ty) && ty->size == 8);
}

static int fp_call(const char *name, int a, int b, Type *retty) {
    int *args = xcalloc((size_t)(b ? 2 : 1), sizeof *args);
    args[0] = a;
    if (b) args[1] = b;
    IrInst *i = em(IR_CALL);
    i->d = new_dreg(retty);
    i->sym = name;
    i->args = args;
    i->nargs = b ? 2 : 1;
    return i->d;
}

static int gen_fp_bin(Node *n) {
    /* a float is one word of single bits; conv_bin made the operands the
     * same type, so float op float takes the single-precision units and double
     * op double the double ones. The result is the operation's own type: a
     * float op's result is already single bits, with no round trip through double. */
    int f = n->lhs->ty->kind == TY_FLOAT; /* the operands' type, not the
        result's: a comparison's n->ty is ty_int (conv_bin) */
    Type *rt = f ? ty_float : ty_double;
    int a = gen(n->lhs), b = gen(n->rhs);
    int r;
    switch (n->kind) {
    case ND_ADD: r = fp_call(f ? "__b32_sadd" : "__b32_dadd", a, b, rt); break;
    case ND_SUB: r = fp_call(f ? "__b32_sadd" : "__b32_dadd", a, fp_call(f ? "__b32_sneg" : "__b32_dneg", b, 0, rt), rt); break; /* a + (-b) */
    case ND_MUL: r = fp_call(f ? "__b32_smul" : "__b32_dmul", a, b, rt); break;
    case ND_DIV: r = fp_call(f ? "__b32_sdiv" : "__b32_ddiv", a, b, rt); break;
    case ND_EQ:  return fp_call(f ? "__b32_seq" : "__b32_deq", a, b, ty_int);
    case ND_NE:  return fp_call(f ? "__b32_sne" : "__b32_dne", a, b, ty_int);
    case ND_LT:  return fp_call(f ? "__b32_slt" : "__b32_dlt", a, b, ty_int);
    case ND_LE:  return fp_call(f ? "__b32_sle" : "__b32_dle", a, b, ty_int);
    default: error_at(n->tok, "internal: bad float operation"); return 0;
    }
    return r;
}

/* a destination register for a value of type ty. */
static int new_dreg(const Type *ty) {
    return is_ll(ty) ? ir_new_vreg64(curf) : ir_new_vreg(curf);
}

/* the integer constant v, in a register of ty's width. */
static int gen_const_t(int64_t v, const Type *ty) {
    IrInst *i = em(IR_CONST);
    i->d = new_dreg(ty);
    i->imm = v;
    return i->d;
}

/* a branch condition as a 32-bit vreg: a 64-bit condition is compared
 * with a wide 0 (ne), the result narrow. */
static int to_cond(int v, const Type *ty) {
    if (is_fp(ty)) /* a floating condition is x != 0.0 (C99 6.8.4.1), through
        the runtime's value compare, so -0.0 is false (cond_negzero_double);
        a float compares in its own width */
        return fp_call(ty->kind == TY_FLOAT ? "__b32_sne0" : "__b32_dne0", v, 0, ty_int);
    if (!is_ll(ty))
        return v;
    int z = gen_const_t(0, ty); /* before the compare: it must be defined first */
    IrInst *i = em(IR_NE);
    i->d = ir_new_vreg(curf);
    i->a = v;
    i->b = z;
    return i->d;
}

/* A vreg holding the integer constant 0, of type ty's width. */
static int gen_zero(const Type *ty) {
    return gen_const_t(0, ty);
}

/* an initializer's value in the declared type: an arithmetic conversion
 * (int -> double, say) is a runtime call, so it must be made here -- storing
 * the raw bits gives a denormal or worse. Only between arithmetic types. */
static int cast_to(int v, const Type *from, const Type *to);
static int gen_init_value(Node *e, const Type *ty) {
    int v = gen(e);
    /* convert across the int/fp line and between float and double --
     * the two differ in width now (a float's word holds single bits). */
    if (e->ty != ty &&
        ((is_integer(e->ty) && is_fp(ty)) || (is_fp(e->ty) && is_integer(ty)) ||
         (is_fp(e->ty) && is_fp(ty) && e->ty->kind != ty->kind)))
        v = cast_to(v, e->ty, ty);
    return v;
}

/* The address of an lvalue: a variable's slot (gen_addr adds *e and e[i] later).
 * Returns a vreg holding the address. */
static int gen_addr(Node *n) {
    if (n->kind == ND_COMPLIT) { /* initialize the new object, then its address */
        IrInst *sl = em(IR_SLOT);
        sl->d = ir_new_vreg(curf);
        sl->slot = n->var->slot;
        int a = sl->d;
        if (is_scalar(n->ty))
            gen_store(a, n->init_tree->has_val /* folded at parse time */
                ? gen_const_t(n->init_tree->sval, n->ty)
                : gen_init_value(n->init_tree->expr, n->ty), n->ty);
        else
            gen_init_tree(a, n->init_tree);
        return a;
    }
    if (n->kind == ND_VAR) {
        Obj *v = n->var->storage ? n->var->storage : n->var; /* a `static` local is a global */
        if (!v->is_local) {
            IrInst *i = em(IR_GLOBAL);
            i->d = ir_new_vreg(curf);
            /* the address of an all-`inline` function names the external
             * definition (C99 6.2.2p5), not the file's private copy */
            i->sym = v->is_function && v->ext_name ? v->ext_name : v->name;
            return i->d;
        }
        IrInst *i = em(IR_SLOT);
        i->d = ir_new_vreg(curf);
        if (n->var->vla_base_slot) /* a VLA's address is the base value in its hidden slot */
            i->slot = n->var->vla_base_slot - 1;
        else
            i->slot = n->var->slot; /* an array's slot is the whole array */
        if (n->var->vla_base_slot)
            return gen_load(i->d, ty_int, 0);
        if (n->var->is_byref) /* the slot holds the address of the caller's copy */
            return gen_load(i->d, ty_int, 0);
        return i->d;
    }
    if (n->kind == ND_DEREF) {
        /* the value of *e is the address: the address of e */
        return gen(n->lhs);
    }
    if (n->kind == ND_MEMBER) { /* the struct's address, plus the offset */
        int a = gen(n->lhs);
        int off = n->member->offset;
        if (off) {
            int o = gen_const(off);
            IrInst *i = em(IR_ADD);
            i->d = ir_new_vreg(curf);
            i->a = a;
            i->b = o;
            return i->d;
        }
        return a;
    }
    error_at(n->tok, "not an lvalue");
}

/* A vreg holding the ty's bytes at the address in a, sign- or zero-extended
 * to 32 bits. */
/* A vreg holding the same value as v, but 0 or 1: the value of an
 * expression of type _Bool (C99 6.2.5: nonzero becomes 1). */
static int mask_bool(int v, const Type *ty) {
    IrInst *z = em(IR_CONST);
    z->d = new_dreg(ty);
    z->imm = 0;
    IrInst *i = em(IR_NE);
    i->d = ir_new_vreg(curf);
    i->a = v;
    i->b = z->d;
    return i->d;
}

static int gen_load(int a, Type *ty, int vol) {
    IrInst *i = em(IR_LOAD);
    i->d = new_dreg(ty); /* wide for long long */
    i->a = a;
    i->size = is_scalar(ty) ? ty->size : 4;
    i->is_signed = !ty->is_unsigned;
    i->is_volatile = vol; /* the lvalue's volatile, passed in (the value's type is unqualified) */
    if (ty->kind == TY_BOOL) /* the value of a _Bool is 0 or 1 */
        return mask_bool(i->d, ty);
    /* a float loads as its single bits, one word; no widening */
    return i->d;
}

/* the volatile of the lvalue n reads: the variable's type, the
 * pointer's pointee, or 0 (a member's type already carries the flag). */
static int lvalue_vol(Node *n) {
    if (n->kind == ND_VAR)
        return n->var->ty->is_volatile;
    if (n->kind == ND_DEREF && is_pointer(n->lhs->ty))
        return n->lhs->ty->base->is_volatile; /* the pointee */
    return 0; /* a subscript's lhs is a pointer sum without a pointer type */
}

/* The ty's bytes at the address in a become v (the value's low ty->size
 * bytes are kept). */
static void gen_store(int a, int v, Type *ty) {
    if (ty->kind == TY_BOOL)
        v = mask_bool(v, ty); /* the value of a _Bool is 0 or 1; before the store, the IR lists it first */
    /* the value arrives in the element's type -- a float's single bits
     * for a float element -- and is stored as it is */
    IrInst *i = em(IR_STORE);
    i->a = a;
    i->b = v;
    i->size = is_scalar(ty) ? ty->size : 4;
    i->is_volatile = ty->is_volatile; /* the lvalue's type carries the flag */
}

/* the bytes __builtin_va_arg advances past a T: the size rounded up to
 * 4, but a struct or union is passed as the address of a copy (one word). */
static int va_arg_advance(const Type *t) {
    if (t->kind == TY_STRUCT || t->kind == TY_UNION)
        return 4;
    return (t->size + 3) & ~3;
}

/* The value of an expression of type from, converted to type to (the
 * lowering of ND_CAST): int, long and pointer pass through; _Bool is v != 0;
 * char and short take their low bytes, sign- or zero-extended. to and
 * from a 64-bit type, sext64 / zext64 (from a signed or unsigned source)
 * and trunc64. */
static int cast_to(int v, const Type *from, const Type *to) {
    if (is_fp(from)) { /* the value's bits are in the from type's
        width -- a float's word holds single bits, a double's the double's */
        int r;
        int f = from->kind == TY_FLOAT;
        if (to->kind == TY_FLOAT) /* float to float passes; double to
            float narrows to the single bits */
            return f ? v : fp_call("__b32_d2f", v, 0, ty_int);
        if (fp_is_double(to)) {
            if (f)
                return fp_call("__b32_f2d", v, 0, (Type *)to); /* a float widens */
            return v; /* double to double passes */
        }
        /* integer targets: the conversion takes the value in its own width */
        if (to->size == 8) { /* only a 64-bit target (long long) takes the
            64-bit conversion; a 32-bit long converts like an int.
            An unsigned 64-bit target wraps mod 2^64 (C99 6.3.1.4p2),
            not the conversion's saturating 2^63: l(v) + (v >= 2^63) * l(v - 2^63).
            For v in [2^63, 2^64) the subtraction is exact (a double's value is
            a multiple of 2^11, a float's of 2^40, so v - 2^63 fits), l(v) is
            the saturated 2^63 and l(v - 2^63) the low part; below 2^63 the
            mask is 0 and l(v) is the whole value. No new runtime function. */
            if (to->is_unsigned) {
                Type *w = f ? ty_float : ty_double;
                int six = f ? gen_const_t((int64_t)0x5F000000, ty_float) /* 2^63's float bits */
                            : gen_const_t((int64_t)0x43E0000000000000LL, ty_double); /* 2^63's bits */
                int m = fp_call(f ? "__b32_sle" : "__b32_dle", six, v, ty_int); /* 1 when v >= 2^63 */
                int t = fp_call(f ? "__b32_sadd" : "__b32_dadd", v,
                                fp_call(f ? "__b32_sneg" : "__b32_dneg", six, 0, w), w);
                int lo = fp_call(f ? "__b32_f2l" : "__b32_d2l", v, 0, ty_llong);
                int hi = fp_call(f ? "__b32_f2l" : "__b32_d2l", t, 0, ty_llong);
                IrInst *z = em(IR_ZEXT64);
                z->d = ir_new_vreg64(curf); z->a = m;
                IrInst *mu = em(IR_MUL);
                mu->d = ir_new_vreg64(curf); mu->a = z->d; mu->b = hi;
                IrInst *ad = em(IR_ADD);
                ad->d = ir_new_vreg64(curf); ad->a = lo; ad->b = mu->d;
                r = ad->d;
            } else
                r = fp_call(f ? "__b32_f2l" : "__b32_d2l", v, 0, ty_llong);
        }
        else if (to->kind == TY_BOOL)
            r = fp_call(f ? "__b32_sne0" : "__b32_dne0", v, 0, (Type *)to);
        else if (to->is_unsigned) /* (unsigned) fp: values from 2^31
            up go through 64 bits and truncate mod 2^32 (conversion's
            d2u ((double) ~0U) gave 0 from d2i's int truncation) */
        {
            int ll = fp_call(f ? "__b32_f2l" : "__b32_d2l", v, 0, ty_llong);
            IrInst *t = em(IR_TRUNC64);
            t->d = ir_new_vreg(curf);
            t->a = ll;
            r = t->d;
        }
        else
            r = fp_call(f ? "__b32_f2i" : "__b32_d2i", v, 0, (Type *)to);
        if (to->kind == TY_CHAR || to->kind == TY_SHORT) {
            IrInst *i = em(to->is_unsigned ? IR_ZEXT : IR_SEXT);
            i->d = ir_new_vreg(curf); i->a = r; i->size = to->size;
            return i->d;
        }
        return r;
    }
    if (is_fp(to)) { /* an integer widens to a double; the runtime
        function takes 64 bits, so a 32-bit source is extended first (without
        it the argument's high half is garbage) */
        if (from->size < 8) { /* any source narrower than 64 bits (char, short,
            _Bool, int) is extended first; only a long long's value is already 64 bits */
            IrInst *i = em(from->is_unsigned ? IR_ZEXT64 : IR_SEXT64);
            i->d = ir_new_vreg64(curf);
            i->a = v;
            v = i->d;
        }
        if (to->kind == TY_FLOAT) /* int to float gives the single bits
            directly (16777217L to a float is 16777216.0) */
            return fp_call(from->is_unsigned ? "__b32_u2f" : "__b32_i2f", v, 0, ty_int);
        v = fp_call(from->is_unsigned ? "__b32_u2d" : "__b32_i2d", v, 0, ty_double);
        return v;
    }
    if (to->kind == TY_BOOL) { /* the target may be qualified */
        int z = gen_zero(from); /* the zero of the value's width */
        IrInst *i = em(IR_NE);
        i->d = ir_new_vreg(curf);
        i->a = v;
        i->b = z;
        return i->d;
    }
    if (is_ll(from) && !is_ll(to)) { /* first the low 32 bits, then narrow as from int */
        IrInst *i = em(IR_TRUNC64);
        i->d = ir_new_vreg(curf);
        i->a = v;
        v = i->d;
    }
    if (to->kind == TY_CHAR || to->kind == TY_SHORT) {
        IrInst *i = em(to->is_unsigned ? IR_ZEXT : IR_SEXT);
        i->d = ir_new_vreg(curf);
        i->a = v;
        i->size = to->size;
        return i->d;
    }
    if (is_ll(to) && !is_ll(from)) { /* 32 bits to 64 */
        IrInst *i = em(from->is_unsigned ? IR_ZEXT64 : IR_SEXT64);
        i->d = ir_new_vreg64(curf);
        i->a = v;
        return i->d;
    }
    return v; /* int, long, pointer, and the truncated ll: pass through */
}

/* A vreg holding the integer constant v. */
static int gen_const(int v) {
    return gen_const_t(v, ty_int);
}

/* the value of the bit-field m at the unit's address a: the unit loaded
 * zero-extended, the field shifted out, sign-extended when signed; a field of
 * 32 bits is the loaded word. */
static int gen_bitfield(int a, Member *m) {
    int W = m->bit_width, bo = m->bit_offset;
    if (is_ll(m->ty)) { /* a 64-bit unit is a load-8 over wide registers */
        IrInst *i = em(IR_LOAD);
        i->d = new_dreg(m->ty);
        i->a = a;
        i->size = 4; /* legal splits on the wide reg pair, not the size */
        i->is_signed = !m->ty->is_unsigned;
        int u = i->d;
        if (W == 64)
            return u;
        uint64_t mask = ((uint64_t)1 << W) - 1;
        int c;
        if (i->is_signed) { /* (u & (mask << bo | ones above)) << k >> k, arithmetic */
            uint64_t c0 = (mask << bo) | (bo + W >= 64 ? 0 : (~0ULL << (bo + W)));
            c = gen_const_t((int64_t)c0, m->ty);
            i = em(IR_AND);
            i->d = new_dreg(m->ty);
            i->a = u;
            i->b = c;
            u = i->d;
            c = gen_const(64 - (bo + W));
            i = em(IR_SHL);
            i->d = new_dreg(m->ty);
            i->a = u;
            i->b = c;
            u = i->d;
            c = gen_const(64 - W); /* the top-down shift brings the field
                down; it reused 64-(bo+W), so a field with an offset (bit_offset
                12, width 52) read back shifted up */
            i = em(IR_SAR);
            i->d = new_dreg(m->ty);
            i->a = u;
            i->b = c;
        } else { /* (u >> bo) & mask */
            if (bo) {
                c = gen_const(bo);
                i = em(IR_SHR);
                i->d = new_dreg(m->ty);
                i->a = u;
                i->b = c;
                u = i->d;
            }
            c = gen_const_t((int64_t)mask, m->ty); /* the mask wide: legal ANDs the word pairs */
            i = em(IR_AND);
            i->d = new_dreg(m->ty);
            i->a = u;
            i->b = c;
        }
        if (W < 32) { /* the expression's type is int, so the
            value must be a register, not a wide pair */
            IrInst *t = em(IR_TRUNC64);
            t->d = ir_new_vreg(curf);
            t->a = i->d;
            return t->d;
        }
        return i->d;
    }
    IrInst *i = em(IR_LOAD);
    i->d = ir_new_vreg(curf);
    i->a = a;
    i->size = m->ty->size;
    i->is_signed = 0;
    int u = i->d;
    if (W == 32)
        return u;
    if (!m->ty->is_unsigned) { /* (u << (32 - bo - W)) >> (32 - W), arithmetic */
        if (32 - bo - W) {
            int c = gen_const(32 - bo - W);
            i = em(IR_SHL);
            i->d = ir_new_vreg(curf);
            i->a = u;
            i->b = c;
            u = i->d;
        }
        int c = gen_const(32 - W);
        i = em(IR_SAR);
        i->d = ir_new_vreg(curf);
        i->a = u;
        i->b = c;
    } else { /* (u >> bo) & mask */
        if (bo) {
            int c = gen_const(bo);
            i = em(IR_SHR);
            i->d = ir_new_vreg(curf);
            i->a = u;
            i->b = c;
            u = i->d;
        }
        int c = gen_const((int32_t)(((uint32_t)1 << W) - 1));
        i = em(IR_AND);
        i->d = ir_new_vreg(curf);
        i->a = u;
        i->b = c;
    }
    return i->d;
}

/* write v (converted to the declared type) into the bit-field m at the
 * unit's address a, keeping the other bits of the unit; return the field's
 * new value, as reading it would give it. */
static int gen_bitfield_store(int a, Member *m, int v, const Type *vty) {
    int W = m->bit_width, bo = m->bit_offset;
    int cv = cast_to(v, vty, m->ty); /* the value in the declared type */
    int r;
    if (is_ll(m->ty)) { /* a 64-bit unit: merge over wide registers, store-8 */
        uint64_t mask = W == 64 ? ~0ULL : ((uint64_t)1 << W) - 1;
        uint64_t ws = mask << bo;
        if (W == 64)
            return gen_store(a, cv, m->ty), cv;
        int cw = gen_const_t((int64_t)ws, m->ty);
        int cn = gen_const_t((int64_t)~ws, m->ty);
        if (bo) { /* the value in the field's bit place, so the mask keeps it */
            int cs = gen_const(bo); /* narrow: legal shifts the word pair by it */
            IrInst *s = em(IR_SHL);
            s->d = new_dreg(m->ty);
            s->a = cv;
            s->b = cs;
            cv = s->d;
        }
        IrInst *ld = em(IR_LOAD); /* the unit, zero-extended */
        ld->d = new_dreg(m->ty);
        ld->a = a;
        ld->size = 4; /* as above: legal rewrites from the wide regs */
        ld->is_signed = 0;
        IrInst *i = em(IR_AND); /* unit & ~ws: the other fields' bits */
        i->d = new_dreg(m->ty);
        i->a = ld->d;
        i->b = cn;
        int u = i->d;
        i = em(IR_AND); /* the value, in the field's W bits */
        i->d = new_dreg(m->ty);
        i->a = cv;
        i->b = cw;
        int c2 = i->d;
        i = em(IR_OR);
        i->d = new_dreg(m->ty);
        i->a = u;
        i->b = c2;
        r = i->d;
        IrInst *st = em(IR_STORE); /* the whole unit, so that the other fields are kept */
        st->a = a;
        st->b = r;
        st->size = 4; /* as above: legal rewrites from the wide regs */
        st->is_volatile = m->ty->is_volatile;
        int c;
        if (bo) {
            c = gen_const(bo); /* the constant first: legal splices the shift's sequence here */
            i = em(IR_SHR);
            i->d = new_dreg(m->ty);
            i->a = r;
            i->b = c;
            r = i->d;
        }
        c = gen_const_t((int64_t)mask, m->ty); /* the mask wide, as above */
        i = em(IR_AND);
        i->d = new_dreg(m->ty);
        i->a = r;
        i->b = c;
        return i->d;
    }
    if (W == 32) {
        gen_store(a, cv, m->ty);
        r = cv;
    } else {
        uint32_t mask = ((uint32_t)1 << W) - 1;
        int us = m->ty->size > 4 ? 4 : m->ty->size; /* a 1-bit field's unit is a whole word */
        IrInst *i = em(IR_LOAD); /* the unit, zero-extended */
        i->d = ir_new_vreg(curf);
        i->a = a;
        i->size = us;
        i->is_signed = 0;
        int u = i->d;
        int c = gen_const((int32_t)~(mask << (uint32_t)bo));
        i = em(IR_AND);
        i->d = ir_new_vreg(curf);
        i->a = u;
        i->b = c;
        u = i->d;
        c = gen_const((int32_t)mask);
        i = em(IR_AND); /* the value, in the field's W bits */
        i->d = ir_new_vreg(curf);
        i->a = cv;
        i->b = c;
        int c2 = i->d;
        int c3 = c2;
        if (bo) {
            c = gen_const(bo);
            i = em(IR_SHL);
            i->d = ir_new_vreg(curf);
            i->a = c2;
            i->b = c;
            c3 = i->d;
        }
        i = em(IR_OR);
        i->d = ir_new_vreg(curf);
        i->a = u;
        i->b = c3;
        r = i->d;
        IrInst *st = em(IR_STORE); /* the whole unit, so that the other fields are kept */
        st->a = a;
        st->b = r;
        st->size = us;
        st->is_volatile = m->ty->is_volatile;
        if (!m->ty->is_unsigned && W < 32) {
            int s = gen_const(32 - W);
            i = em(IR_SHL);
            i->d = ir_new_vreg(curf);
            i->a = c2;
            i->b = s;
            int s2 = i->d;
            s = gen_const(32 - W);
            i = em(IR_SAR);
            i->d = ir_new_vreg(curf);
            i->a = s2;
            i->b = s;
            r = i->d;
        } else
            r = c2;
    }
    return r;
}

/* The lowering of ?:, and of && and ||: branch to two blocks, each generating
 * a value, copying it into the result, then a join block. */
static int gen_ternary(int c, const Type *rty, Node *t, Node *e) {
    /* the arms are converted to rty at parse (parse_cond), so the join
     * register is the result type's own width -- a float's single bits */
    int r = new_dreg(rty); /* the value's width */
    Block *bt = ir_new_block(curf), *be = ir_new_block(curf), *bj = ir_new_block(curf);
    IrInst *i = em(IR_BR);
    i->a = c;
    i->target = bt;
    i->target2 = be;
    cur = place(bt);
    int tv = gen(t);
    i = em(IR_COPY);
    i->d = r; i->a = tv;
    i = em(IR_JMP); i->target = bj;
    cur = place(be);
    int ev = gen(e);
    i = em(IR_COPY);
    i->d = r; i->a = ev;
    i = em(IR_JMP); i->target = bj;
    cur = place(bj);
    return r;
}

/* && short-circuits to 0 when the left is 0; || short-circuits to 1 when it is
 * not. The other arm computes (right != 0). Both are ternaries, built from
 * synthetic nodes. */
static int gen_short(Node *n, int is_or) {
    /* a && (or ||) chain parses left-nested, and recursing on the left
     * operand crashed on long chains. Flatten the chain and lower it with one
     * branch per term, so a chain of any length compiles without recursion. */
    NodeKind op = is_or ? ND_LOGOR : ND_LOGAND;
    int cap = 16, k = 0;
    Node **terms = xcalloc((size_t)cap, sizeof *terms);
    Node *base = n;
    while (base->kind == op) {
        if (k == cap) {
            cap *= 2;
            terms = mem_realloc(terms, (size_t)cap * sizeof *terms);
        }
        terms[k++] = base->rhs;
        base = base->lhs;
    }
    int r = new_dreg(n->ty);
    /* two disjoint arms define r and jump to an empty join (the shape
     * gen_ternary uses): defining r in the join block itself as well left it
     * with no phi, so every read took the join's value -- (0 && 1) returned 1. */
    Block *bshort = ir_new_block(curf), *bfull = ir_new_block(curf), *ball = ir_new_block(curf);
    /* base first, then the terms outward: terms[] holds them outermost-first
     * (terms[0] is the top node's rhs), so position p takes terms[k - p]. */
    for (int p = 0; p <= k; p++) {
        Node *t = p == 0 ? base : terms[k - p];
        Block *nx = p == k ? bfull : ir_new_block(curf);
        int lv = to_cond(gen(t), t->ty); /* the condition is 32-bit */
        IrInst *i = em(IR_BR);
        i->a = lv;
        i->target = is_or ? bshort : nx;
        i->target2 = is_or ? nx : bshort;
        if (p < k)
            cur = place(nx);
    }
    /* the arms copy from a fresh constant register instead of defining
     * r directly: two const defs of one register let a later pass settle on
     * the last one -- (0 || 3) compiled to 0. The COPY is what gen_ternary
     * uses and what survives the passes. */
    cur = place(bshort);
    IrInst *i = em(IR_CONST);
    int cs = new_dreg(n->ty);
    i->d = cs; i->imm = is_or;
    i = em(IR_COPY);
    i->d = r; i->a = cs;
    i = em(IR_JMP); i->target = ball;
    cur = place(bfull);
    i = em(IR_CONST);
    int cf = new_dreg(n->ty);
    i->d = cf; i->imm = !is_or;
    i = em(IR_COPY);
    i->d = r; i->a = cf;
    i = em(IR_JMP); i->target = ball;
    cur = place(ball);
    free(terms);
    return r;
}

static int gen(Node *e) {
    switch (e->kind) {
    case ND_NUM: {
        IrInst *i = em(IR_CONST);
        /* a float constant is one word of single bits; the parser keeps
         * a float literal's value as a double (parse_primary), so convert it
         * natively here. A double's (or long double's) bits pass through. */
        i->d = new_dreg(e->ty);
        if (e->ty->kind == TY_FLOAT) {
            double d;
            uint32_t fb;
            memcpy(&d, &e->val, 8);
            float f = (float)d;
            memcpy(&fb, &f, 4);
            i->imm = fb;
        } else
            i->imm = e->val;
        return i->d;
    }
    case ND_NEG:
        if (is_fp(e->lhs->ty)) /* negation in the value's own width */
            return fp_call(e->lhs->ty->kind == TY_FLOAT ? "__b32_sneg" : "__b32_dneg", gen(e->lhs), 0, e->lhs->ty);
        return gen_un(e, IR_NEG);
    case ND_BITNOT:
        return gen_un(e, IR_NOT);
    case ND_NOT: {
        int a = gen(e->lhs);
        if (is_fp(e->lhs->ty)) /* ! of a float is a compare with zero (torture 20080529-1), not the bit pattern's; in the value's own width */
            return fp_call(e->lhs->ty->kind == TY_FLOAT ? "__b32_seq" : "__b32_deq", a, gen_zero(e->lhs->ty), ty_int);
        int z = gen_zero(e->lhs->ty); /* the zero of the value's width */
        IrInst *i = em(IR_EQ);
        i->d = ir_new_vreg(curf);
        i->a = a;
        i->b = z;
        return i->d;
    }
    case ND_ADD:
        return gen_bin(e, IR_ADD);
    case ND_SUB:
        return gen_bin(e, IR_SUB);
    case ND_MUL:
        return gen_bin(e, IR_MUL);
    case ND_DIV: /* unsigned when the op's type (or a pointer) is unsigned */
        return (is_pointer(e->lhs->ty) || e->ty->is_unsigned)
            ? gen_bin(e, IR_DIVU) : gen_bin(e, IR_DIVS);
    case ND_MOD:
        return (is_pointer(e->lhs->ty) || e->ty->is_unsigned)
            ? gen_bin(e, IR_MODU) : gen_bin(e, IR_MODS);
    case ND_BITAND:
        return gen_bin(e, IR_AND);
    case ND_BITOR:
        return gen_bin(e, IR_OR);
    case ND_BITXOR:
        return gen_bin(e, IR_XOR);
    case ND_SHL:
        return gen_bin(e, IR_SHL);
    case ND_SHR: /* a logical shift when the lhs was promoted to unsigned */
        return (is_pointer(e->lhs->ty) || e->ty->is_unsigned)
            ? gen_bin(e, IR_SHR) : gen_bin(e, IR_SAR);
    case ND_EQ:
        return gen_bin(e, IR_EQ);
    case ND_NE:
        return gen_bin(e, IR_NE);
    case ND_LT:
        return e->is_unsigned_cmp ? gen_bin(e, IR_LTU) : gen_bin(e, IR_LTS);
    case ND_LE:
        return e->is_unsigned_cmp ? gen_bin(e, IR_LEU) : gen_bin(e, IR_LES);
    case ND_LOGAND:
        return gen_short(e, 0);
    case ND_LOGOR:
        return gen_short(e, 1);
    case ND_COND: {
        int c = to_cond(gen(e->cond), e->cond->ty); /* the condition is 32-bit */
        if (e->ty == ty_void) { /* a void ?: is evaluated for its side effects */
            Block *bt = ir_new_block(curf), *be = ir_new_block(curf), *bj = ir_new_block(curf);
            IrInst *i = em(IR_BR);
            i->a = c;
            i->target = bt;
            i->target2 = be;
            cur = place(bt);
            gen(e->then);
            i = em(IR_JMP); i->target = bj;
            cur = place(be);
            gen(e->els);
            i = em(IR_JMP); i->target = bj;
            cur = place(bj);
            return ir_new_vreg(curf);
        }
        return gen_ternary(c, e->ty, e->then, e->els);
    }
    case ND_COMMA:
        gen(e->lhs);
        return gen(e->rhs);
    case ND_CAST: /* the value is converted to e->ty */
        return cast_to(gen(e->lhs), e->lhs->ty, e->ty); /* the source's type */
    case ND_VLASIZE: { /* sizeof of a variably modified type */
        if (e->var && e->var->vla_bytes_slot) {
            IrInst *i = em(IR_SLOT);
            i->d = ir_new_vreg(curf);
            i->slot = e->var->vla_bytes_slot - 1;
            return gen_load(i->d, ty_int, 0);
        }
        return gen(e->lhs); /* the product node built at parse time */
    }
    case ND_VAR:
        /* a struct or union value is the address of the variable */
        if (e->ty->kind == TY_STRUCT || e->ty->kind == TY_UNION)
            return gen_addr(e);
        return gen_load(gen_addr(e), e->ty, lvalue_vol(e));
    case ND_COMPLIT: /* the value is the initialized object (or its load) */
        if (is_scalar(e->ty))
            return gen_load(gen_addr(e), e->ty, 0);
        return gen_addr(e);
    case ND_ADDR: /* the address of an lvalue (or of an array: its decay) */
        return gen_addr(e->lhs);
    case ND_DEREF: /* the value stored at the address */
        /* the value of *p of a struct or union is the address */
        if (e->ty->kind == TY_STRUCT || e->ty->kind == TY_UNION)
            return gen(e->lhs);
        return gen_load(gen(e->lhs), e->ty, lvalue_vol(e));
    case ND_MEMBER: { /* the value of e.m (or e->m) */
        int a = gen_addr(e);
        if (e->member->bit_width) /* a bit-field */
            return gen_bitfield(a, e->member);
        if (is_scalar(e->ty))
            return gen_load(a, e->ty, e->ty->is_volatile);
        return a; /* an aggregate member: the value is the address of the member */
    }
    case ND_ASSIGN: {
        int a = gen_addr(e->lhs);
        int v = gen(e->rhs);
        if (e->lhs->ty->kind == TY_STRUCT || e->lhs->ty->kind == TY_UNION) {
            /* the bytes are copied; the value of the assignment is the destination */
            IrInst *i = em(IR_MEMCPY);
            i->a = a;
            i->b = v;
            i->imm = e->lhs->ty->size;
            i->size = e->lhs->ty->align > 4 ? 4 : e->lhs->ty->align;
            return a;
        }
        if (e->lhs->kind == ND_MEMBER && e->lhs->member->bit_width)
            return gen_bitfield_store(a, e->lhs->member, v, e->rhs->ty);
        if (is_fp(e->lhs->ty) && !is_fp(e->rhs->ty)) /* C99 6.5.16.2: an integer
            converts to the destination's type before the store (float too,
            not just double and long double -- the raw int bits were stored) */
            v = cast_to(v, e->rhs->ty, e->lhs->ty);
        else if (is_fp(e->rhs->ty) && !is_fp(e->lhs->ty) && e->lhs->ty->size <= 8) /* a double to an int, long or long long converts (the raw bits would be stored) */
            v = cast_to(v, e->rhs->ty, e->lhs->ty);
        else if (is_fp(e->lhs->ty) && is_fp(e->rhs->ty) &&
                 e->lhs->ty->kind != e->rhs->ty->kind) /* float and double differ in width (C99 6.5.16.2: the usual arithmetic conversions) */
            v = cast_to(v, e->rhs->ty, e->lhs->ty);
        gen_store(a, v, e->lhs->ty);
        return v;
    }
    case ND_VA_START: { /* ap = the address just after the named parameters' words */
        if (!curf || !curf->is_variadic)
            error_at(e->tok, "'va_start' used in a function with fixed arguments");
        /* e->rhs (last) is a name and is otherwise ignored (C99) */
        IrInst *vs = em(IR_VASTART);
        vs->d = new_dreg(e->lhs->ty); /* the va_list is a pointer */
        gen_store(gen_addr(e->lhs), vs->d, e->lhs->ty);
        return vs->d;
    }
    case ND_VA_ARG: { /* p = ap; ap = p + n; value = *(T *)p */
        int p = gen(e->lhs); /* the current address */
        int value = gen_load(p, e->ty, 0); /* read a T at p */
        int n = gen_const_t(va_arg_advance(e->ty), ty_int); /* the step, defined before the add */
        IrInst *add = em(IR_ADD);
        add->d = new_dreg(e->lhs->ty);
        add->a = p;
        add->b = n;
        gen_store(gen_addr(e->lhs), add->d, e->lhs->ty);
        return value;
    }
    case ND_VA_END: /* it evaluates ap and does nothing */
        return gen(e->lhs);
    case ND_ASSIGN_OP: {
        /* the floating-point forms of +,-,*,/ compute in double and
         * store back; the integer path below would multiply bit patterns. */
        if ((is_fp(e->lhs->ty) || is_fp(e->rhs->ty)) &&
            (e->op == ND_ADD || e->op == ND_SUB || e->op == ND_MUL || e->op == ND_DIV)) {
            /* the operation takes the common type's width -- single
             * precision when both operands are float (conv_bin's rule), else
             * double; a float operand widens to the common type. */
            int f = is_fp(e->lhs->ty) && e->lhs->ty->kind == TY_FLOAT &&
                (!is_fp(e->rhs->ty) || e->rhs->ty->kind == TY_FLOAT);
            Type *ct = f ? ty_float : ty_double;
            int a = gen_addr(e->lhs);
            int l = gen_load(a, e->lhs->ty, lvalue_vol(e->lhs));
            int r = gen(e->rhs);
            if (!is_fp(e->rhs->ty))
                r = cast_to(r, e->rhs->ty, ct);
            else if (!is_fp(e->lhs->ty)) {
                l = cast_to(l, e->lhs->ty, ty_double);
                if (e->rhs->ty->kind == TY_FLOAT)
                    r = fp_call("__b32_f2d", r, 0, ty_double);
            } else if (!f && e->lhs->ty->kind != e->rhs->ty->kind) { /* one
                operand float, the other double: widen the float. The kind test
                matters -- !f alone also holds when both are double, and then
                the else below would f2d a double. */
                if (e->lhs->ty->kind == TY_FLOAT)
                    l = fp_call("__b32_f2d", l, 0, ty_double);
                else
                    r = fp_call("__b32_f2d", r, 0, ty_double);
            }
            int res;
            if (e->op == ND_SUB)
                res = fp_call(f ? "__b32_sadd" : "__b32_dadd", l, fp_call(f ? "__b32_sneg" : "__b32_dneg", r, 0, ct), ct);
            else if (e->op == ND_ADD)
                res = fp_call(f ? "__b32_sadd" : "__b32_dadd", l, r, ct);
            else if (e->op == ND_MUL)
                res = fp_call(f ? "__b32_smul" : "__b32_dmul", l, r, ct);
            else
                res = fp_call(f ? "__b32_sdiv" : "__b32_ddiv", l, r, ct);
            int nv = cast_to(res, ct, e->lhs->ty);
            gen_store(a, nv, e->lhs->ty);
            return nv;
        }
        /* The signed integer forms of the compound operators. */
        static const IrOp bin[] = {
            [ND_ADD] = IR_ADD, [ND_SUB] = IR_SUB, [ND_MUL] = IR_MUL, [ND_DIV] = IR_DIVS,
            [ND_MOD] = IR_MODS, [ND_SHL] = IR_SHL, [ND_SHR] = IR_SAR,
            [ND_BITAND] = IR_AND, [ND_BITXOR] = IR_XOR, [ND_BITOR] = IR_OR,
        };
        /* The rhs was converted to the common type by the parser; the
         * unsigned forms of /, % and >> go with it. */
        unsigned int uns = e->rhs->ty->is_unsigned;
        IrOp op = bin[e->op];
        if (uns && (e->op == ND_DIV || e->op == ND_MOD || e->op == ND_SHR))
            op = e->op == ND_DIV ? IR_DIVU : e->op == ND_MOD ? IR_MODU : IR_SHR;
        int a = gen_addr(e->lhs);
        /* a bit-field operand is read as a bit-field (type int) */
        int bf = e->lhs->kind == ND_MEMBER && e->lhs->member->bit_width;
        int l = bf ? gen_bitfield(a, e->lhs->member) : gen_load(a, e->lhs->ty, lvalue_vol(e->lhs));
        int r = gen(e->rhs);
        if ((op == IR_SHL || op == IR_SHR || op == IR_SAR) && is_ll(e->rhs->ty)) {
            /* the shift count is int (C99 6.5.7), the value keeps its width */
            IrInst *t = em(IR_TRUNC64);
            t->d = ir_new_vreg(curf);
            t->a = r;
            r = t->d;
        }
        if (is_ll(e->lhs->ty) != is_ll(e->rhs->ty)) /* the loaded operand to the common type */
            l = cast_to(l, bf ? (e->lhs->member->ty->is_unsigned ? ty_uint : ty_int) : e->lhs->ty, e->rhs->ty);
        /* a bit-field's value is an int, converted from its declared signedness */
        IrInst *i = em(op);
        i->d = new_dreg(e->rhs->ty); /* the common type's width */
        i->a = l;
        i->b = r;
        if (bf) /* written as a bit-field; the value is the new field value */
            return gen_bitfield_store(a, e->lhs->member, i->d, e->rhs->ty); /* the common type */
        /* the value and the stored result are converted back to the
         * operand's type */
        int nv = cast_to(i->d, e->rhs->ty, e->lhs->ty);
        gen_store(a, nv, e->lhs->ty);
        return nv;
    }
    case ND_PRE_INC:
    case ND_PRE_DEC:
    case ND_POST_INC:
    case ND_POST_DEC: {
        int inc = e->kind == ND_PRE_INC || e->kind == ND_POST_INC;
        int a = gen_addr(e->lhs);
        /* a bit-field operand is read as a bit-field (type int) */
        int bf = e->lhs->kind == ND_MEMBER && e->lhs->member->bit_width;
        int l = bf ? gen_bitfield(a, e->lhs->member) : gen_load(a, e->lhs->ty, lvalue_vol(e->lhs));
        if (is_fp(e->lhs->ty)) {
            /* ++/-- computes in the operand's own width and stores
             * back; the integer path below would add 1 to the bit pattern. */
            Type *fty = e->lhs->ty;
            int f = fty->kind == TY_FLOAT;
            int one = cast_to(gen_const_t(1, ty_int), ty_int, fty);
            int res = fp_call(f ? "__b32_sadd" : "__b32_dadd", l,
                              inc ? one : fp_call(f ? "__b32_sneg" : "__b32_dneg", one, 0, fty), fty);
            gen_store(a, res, e->lhs->ty);
            return (e->kind == ND_PRE_INC || e->kind == ND_PRE_DEC) ? res : l; /* the old value on postfix */
        }
        int step = gen_const_t(e->val, e->lhs->ty); /* 1 for an int, the size for a pointer; the operand's width */
        IrInst *i = em(inc ? IR_ADD : IR_SUB);
        i->d = new_dreg(e->lhs->ty);
        i->a = l;
        i->b = step;
        if (bf) {
            int nv = gen_bitfield_store(a, e->lhs->member, i->d, e->lhs->ty);
            return (e->kind == ND_PRE_INC || e->kind == ND_PRE_DEC) ? nv : l; /* the old value on postfix */
        }
        int nv = cast_to(i->d, e->lhs->ty, e->lhs->ty); /* the new value in the operand's type */
        gen_store(a, nv, e->lhs->ty);
        return (e->kind == ND_PRE_INC || e->kind == ND_PRE_DEC) ? nv : l; /* the old value on postfix */
    }
    case ND_CALL: {
        int nargs = e->nargs;
        int nextra = (e->ty->kind == TY_STRUCT || e->ty->kind == TY_UNION) ? 1 : 0;
        int *args = xcalloc((size_t)(nargs + nextra), sizeof *args);
        int k = 0;
        if (nextra) { /* a slot for the result, its address as the first argument */
            int slot = ir_new_slot(curf, e->ty->size, e->ty->align);
            IrInst *sl = em(IR_SLOT);
            sl->d = ir_new_vreg(curf);
            sl->slot = slot;
            args[k++] = sl->d;
        }
        int ai = 0; /* the argument's position, for the parameter's type below */
        for (Node *a = e->args; a; a = a->next, ai++) {
            if (a->ty->kind == TY_STRUCT || a->ty->kind == TY_UNION) {
                /* a slot of the argument's size and alignment, a copy into it,
                 * and its address as the argument */
                int slot = ir_new_slot(curf, a->ty->size, a->ty->align);
                int sa = gen(a);
                IrInst *sl = em(IR_SLOT);
                sl->d = ir_new_vreg(curf);
                sl->slot = slot;
                IrInst *mc = em(IR_MEMCPY);
                mc->a = sl->d;
                mc->b = sa;
                mc->imm = a->ty->size;
                mc->size = a->ty->align > 4 ? 4 : a->ty->align;
                args[k++] = sl->d;
                continue;
            }
            int v = gen(a);
            /* a float argument is one word of float bits and passes
             * as it is; a double parameter widens it (f2d), a float parameter
             * narrows a double argument (d2f), and an int argument to a float
             * parameter converts straight to the single bits. */
            Type *pty = (e->func && e->func->ty->kind == TY_FUNC &&
                         e->func->ty->params && ai < e->func->ty->nparams)
                        ? e->func->ty->params[ai] : (Type *)0;
            if (pty && fp_is_double(pty) && !is_fp(a->ty)) /* C99 6.5.2.2: an
                integer argument converts to a double parameter (g2(i) with i a
                long and g2 taking a double passed the raw bits) */
                v = cast_to(v, a->ty, pty);
            else if (pty && fp_is_double(pty) && a->ty->kind == TY_FLOAT) /* a float argument widens for a double parameter */
                v = fp_call("__b32_f2d", v, 0, ty_double);
            else if (pty && fp_is_double(a->ty) && pty->kind == TY_FLOAT) /*
                a double argument narrows to the single bits for a float parameter
                (a float+double mix, C usual conversions); a float argument
                to a float parameter passes as it is, one word of single bits */
                v = fp_call("__b32_d2f", v, 0, ty_int);
            else if (pty && pty->kind == TY_FLOAT && !is_fp(a->ty)) /*
                an int argument converts to a float parameter, straight
                to the single bits */
                v = cast_to(v, a->ty, pty);
            else if (pty && !is_fp(pty) && pty->size <= 8 && is_fp(a->ty)) /* a double argument to an int parameter converts (stdarg-3's bar (d + 4.0) passed the raw bits) */
                v = cast_to(v, a->ty, pty);
            args[k++] = v;
        }
        if (e->func) { /* a call by name */
            IrInst *i = em(IR_CALL);
            i->d = nextra ? args[0]
                : new_dreg(e->ty); /* wide for a 64-bit result; a float result is one word of single bits */
            i->sym = e->func->name;
            i->args = args;
            i->nargs = nargs + nextra;
            i->is_variadic = e->func->ty->is_variadic; /* the callee's ', ...' */
            return i->d;
        }
        /* a call through a function pointer: the callee's address in a */
        int a = gen(e->lhs); /* before the call: its load must precede it */
        IrInst *i = em(IR_CALLI);
        i->is_variadic = e->lhs->ty->base->is_variadic; /* through the pointer */
        i->d = nextra ? args[0]
            : new_dreg(e->ty); /* a float result is one word of single bits */
        i->a = a;
        i->args = args;
        i->nargs = nargs + nextra;
        return i->d;
    }
    default:
        break;
    }
    error_at(e->tok, "cannot lower this expression");
}

/* The break and continue targets of the enclosing loops, innermost first.
 * break_depth orders the enclosing loops and switches: break leaves the
 * one entered last (a switch may be inside a loop or vice versa). */
static int break_depth;
static struct Loop {
    struct Loop *outer;
    Block *br, *cont;
    int depth;
    int vdepth; /* the lexical depth where the loop was entered */
} *loops;

static void enter_loop(Block *br, Block *cont) {
    struct Loop *l = xcalloc(1, sizeof *l);
    l->outer = loops;
    l->br = br;
    l->cont = cont;
    l->depth = ++break_depth;
    l->vdepth = vdepth;
    loops = l;
}

static void leave_loop(void) {
    loops = loops->outer;
}

/* The innermost enclosing switch, for the dispatch chain and break.
 * The chain is one compare block per case, in source order: t = eq v c;
 * br t Lcase Lnext, and Lnext is the next compare, or the default, or the
 * exit. It is emitted at the first case of the body. */
static struct SwitchCtx {
    struct SwitchCtx *outer;
    int v;        /* the switch's value, as its type */
    const Type *vty; /* the switch's value's type (the width of the cases) */
    struct CRef *cases; /* the ND_CASE and ND_DEFAULT, in source order */
    Block *exit;  /* after the switch's body */
    Block *def;   /* the default's block, or NULL */
    int chain_done;
    int depth;
    int vdepth; /* the lexical depth where the switch was entered */
} *switches;

/* vreg = the product of an array type's dimensions: bound * ... * element size */
static int gen_dim_product(Type *t) {
    int acc = -1;
    for (; t->kind == TY_ARRAY; t = t->base) {
        int d;
        if (t->vla_saved && t->vla_saved->vla_bytes_slot) { /* the size saved at the VLA typedef's declaration */
            IrInst *i = em(IR_SLOT);
            i->d = ir_new_vreg(curf);
            i->slot = t->vla_saved->vla_bytes_slot - 1;
            d = gen_load(i->d, ty_int, 0);
        } else if (t->vla_node) {
            d = gen(t->vla_node);
            if (t->vla_node->ty->size > 4) { /* a long long or unsigned long long dim becomes size_t (32 bits) first, as gcc -m32 does (C99 6.7.5.2); a 64-bit operand in the MUL below broke the verifier */
                IrInst *tr = em(IR_TRUNC64);
                tr->d = ir_new_vreg(curf);
                tr->a = d;
                d = tr->d;
            }
        }
        else {
            IrInst *c = em(IR_CONST);
            c->d = ir_new_vreg(curf);
            c->imm = t->array_len;
            d = c->d;
        }
        if (acc < 0)
            acc = d;
        else {
            IrInst *m = em(IR_MUL);
            m->d = ir_new_vreg(curf);
            m->a = acc;
            m->b = d;
            acc = m->d;
        }
    }
    if (acc < 0)
        acc = gen_const(1);
    int esz = gen_const(t->size); /* the const must be defined before its read */
    IrInst *m = em(IR_MUL);
    m->d = ir_new_vreg(curf);
    m->a = acc;
    m->b = esz;
    return m->d;
}

/* restore sp past the VLAs of every active scope at least this deep */
static void vla_restore(int depth) {
    while (vscopes && vscopes->depth >= depth) {
        struct VScope *sc = vscopes;
        vscopes = sc->next;
        if (sc->nop) /* a typedef's scope never moved sp */
            continue;
        IrInst *sl = em(IR_SLOT);
        sl->d = ir_new_vreg(curf);
        sl->slot = sc->slot;
        IrInst *ld = em(IR_LOAD);
        ld->d = ir_new_vreg(curf);
        ld->a = sl->d;
        ld->size = 4;
        em(IR_SETSP)->a = ld->d;
    }
}

/* restore sp from a scope's saved slot, spliced in before `jmp` */
static void vla_restore_before(IrInst *jmp, int slot) {
    for (Block *b = curf->blocks; b; b = b->next) {
        IrInst *prev = NULL;
        for (IrInst *i = b->first; i; prev = i, i = i->next) {
            if (i != jmp)
                continue;
            IrInst *sl = xcalloc(1, sizeof *sl);
            sl->op = IR_SLOT;
            sl->d = sl->a = sl->b = sl->d2 = -1;
            sl->d = ir_new_vreg(curf);
            sl->slot = slot;
            IrInst *ld = xcalloc(1, sizeof *ld);
            ld->op = IR_LOAD;
            ld->d = ld->a = ld->b = ld->d2 = -1;
            ld->d = ir_new_vreg(curf);
            ld->a = sl->d;
            ld->size = 4;
            IrInst *sp = xcalloc(1, sizeof *sp);
            sp->op = IR_SETSP;
            sp->d = sp->a = sp->b = sp->d2 = -1;
            sp->a = ld->d;
            sl->next = ld;
            ld->next = sp;
            sp->next = jmp;
            if (prev)
                prev->next = sl;
            else
                b->first = sl;
            if (b->last == jmp)
                b->last = sp;
            return;
        }
    }
}

/* a leaf without a value: a scalar with no expression, an inactive
 * union, or a child that is empty. Then the object's other bytes must be 0. */
static int init_empty(Initializer *n) {
    if (n->expr || n->has_val) /* a value for the whole subobject: its bytes are all set */
        return 0;
    if (n->ty->kind == TY_UNION) /* the active member's leaves (or all, if none) */
        return n->active < 0 ? 1 : init_empty(n->children[n->active]);
    if (!n->children)
        return 1;
    if (n->ty->kind == TY_ARRAY && !n->ty->unsized &&
        (size_t)n->nchildren < (size_t)n->ty->array_len)
        return 1; /* the missing tail elements are zero */
    for (int i = 0; i < n->nchildren; i++)
        if (init_empty(n->children[i]))
            return 1;
    return 0;
}

/* The address of n's unit: the base plus the offset, in a register. */
static int init_leaf_addr(int base, int off) {
    if (off == 0)
        return base;
    int c = gen_const(off);
    int v = ir_new_vreg(curf);
    IrInst *i = em(IR_ADD);
    i->d = v;
    i->a = base;
    i->b = c;
    return v;
}

/* the leaves with a value, stored at n's offset in the object, in the
 * tree's order (children in the type's order, as for the global's bytes). */
static void gen_init_leaf(int addr, Initializer *n, int off, Member *m) {
    Type *t = n->ty;
    if (n->expr && (t->kind == TY_STRUCT || t->kind == TY_UNION)) { /* a whole value */
        int v = gen(n->expr);
        int dst = init_leaf_addr(addr, off);
        IrInst *i = em(IR_MEMCPY);
        i->a = dst;
        i->b = v;
        i->imm = t->size;
        i->size = t->align > 4 ? 4 : t->align;
        return;
    }
    if (t->kind == TY_UNION) {
        if (n->active < 0)
            return;
        Member *am = t->members;
        for (int i = 0; i < n->active; i++)
            am = am->next;
        gen_init_leaf(addr, n->children[n->active], off + am->offset, am);
        return;
    }
    if (t->kind == TY_ARRAY) {
        for (int i = 0; i < n->nchildren; i++)
            gen_init_leaf(addr, n->children[i], off + i * t->base->size, NULL);
        return;
    }
    if (t->kind == TY_STRUCT) {
        Member *mm = t->members;
        for (int i = 0; i < n->nchildren; i++, mm = mm->next)
            gen_init_leaf(addr, n->children[i], off + mm->offset, mm);
        return;
    }
    if (!n->expr && !n->has_val) /* an empty scalar: the zero fill wrote it */
        return;
    int v = n->has_val ? gen_const_t(n->sval, n->ty) : gen(n->expr);
    if (!n->has_val && ((is_integer(n->expr->ty) && is_fp(t)) || /* C99 6.7.9:
        the initializer converts to the element's type before the store;
        float and double differ in width, so fp initializers convert too */
        (is_fp(n->expr->ty) && is_fp(t) && n->expr->ty->kind != t->kind)))
        v = cast_to(v, n->expr->ty, t);
    if (m && m->bit_width) { /* a bit-field: a write into its unit */
        gen_bitfield_store(init_leaf_addr(addr, off), m, v, m->ty);
        return;
    }
    /* no narrowing here -- an initializer's float is already one word of
        single bits, and the cast above made
        a mixed float/double initializer the target's width. */
    IrInst *st = em(IR_STORE);
    st->a = addr;
    st->b = v;
    st->size = t->size;
    st->imm = off;
}

/* an empty leaf makes the whole object's bytes 0, then the values are
 * stored over them, one per leaf with a value, in the tree's order. */
static void gen_init_tree(int addr, Initializer *n) {
    if (init_empty(n)) {
        IrInst *z = em(IR_ZERO);
        z->a = addr;
        z->imm = n->ty->size;
        z->size = n->ty->align > 4 ? 4 : n->ty->align;
    }
    gen_init_leaf(addr, n, 0, NULL);
}

/* The dispatch chain, one compare block per case, in source order; the
 * no-match path goes to the next compare, and after the last one to default
 * or the exit. Emitted at cur, at the first case, or earlier: at the switch,
 * when the body is a compound. */
static int stmt_has_label(Node *s) {
    if (!s)
        return 0;
    switch (s->kind) {
    case ND_CASE:
    case ND_DEFAULT:
        return 1;
    case ND_LABEL: /* a case can sit under it, and a goto can jump here */
        return 1;
    case ND_BLOCK:
        for (Node *st = s->body; st; st = st->next)
            if (stmt_has_label(st))
                return 1;
        return 0;
    case ND_IF:
        return stmt_has_label(s->then) || stmt_has_label(s->els);
    case ND_WHILE:
    case ND_DO:
    case ND_FOR:
        return stmt_has_label(s->body);
    default:
        return 0;
    }
}

static void switch_chain(struct SwitchCtx *sc) {
    if (sc->chain_done)
        return;
    struct CRef *c = sc->cases;
    while (c && c->n->kind == ND_DEFAULT)
        c = c->next;
    if (c) {
        /* always jump to the first compare: if the switch value came
         * from ?: / && / || the block is an empty join that would
         * otherwise fall through into the first case's block */
        if (!(cur->last && ir_is_terminator(cur->last->op)))
            em(IR_JMP)->target = c->n->cblock;
        cur = place(c->n->cblock);
        for (;;) {
            int b = gen_const_t(c->n->val, sc->vty); /* before the EQ: it emits its const; the value's width */
            int t = ir_new_vreg(curf);
            IrInst *i = em(IR_EQ);
            i->d = t;
            i->a = sc->v;
            i->b = b;
            i = em(IR_BR);
            i->a = t;
            i->target = c->n->block;
            c = c->next;
            while (c && c->n->kind == ND_DEFAULT)
                c = c->next;
            i->target2 = c ? c->n->cblock : (sc->def ? sc->def : sc->exit);
            if (!c)
                break;
            cur = place(c->n->cblock);
        }
    } else if (sc->def) { /* no cases, a default: always to it */
        if (cur != sc->def && !(cur->last && ir_is_terminator(cur->last->op)))
            em(IR_JMP)->target = sc->def;
        cur = place(sc->def);
    }
    sc->chain_done = 1;
}

/* case and default labels reachable by the dispatch below the
 * VLA declaration they would skip. vline/vcol: the last VLA declaration in the lists
 * around st (0 = none); nested blocks keep it, so a label in a block the declaration
 * is in, however deep, is refused. */
static void vla_case_walk(Node *st, int vline, int vcol) {
    for (; st; st = st->next) {
        if (st->kind == ND_INIT && st->var->ty && has_vla_dim(st->var->ty)) {
            vline = st->tok ? st->tok->line : 0;
            vcol = st->tok ? st->tok->col : 0;
            continue;
        }
        if ((st->kind == ND_CASE || st->kind == ND_DEFAULT) && vline && st->tok &&
            (st->tok->line > vline || (st->tok->line == vline && st->tok->col > vcol)))
            error_at(st->tok, "jump into the scope of a variably modified type");
        Node *kid = NULL;
        switch (st->kind) {
        case ND_BLOCK: case ND_IF: case ND_WHILE: case ND_DO: case ND_FOR:
        case ND_LABEL: case ND_CASE: case ND_DEFAULT: case ND_SWITCH:
            kid = st->body;
            break;
        default:
            break;
        }
        if (kid) /* the body, however deep: a stacked `case a: case b:` too */
            vla_case_walk(kid->kind == ND_BLOCK ? kid->body : kid, vline, vcol);
    }
}

static void gen_stmt(Node *s) {
    switch (s->kind) {
    case ND_NULL_STMT:
        return;
    case ND_INIT: {
        /* the address: a local's slot, or a `static` local's global */
        int addr;
        Obj *v = s->var->storage ? s->var->storage : s->var;
        if (has_vla_dim(s->var->ty) && v->is_typedef) {
            /* a VLA typedef: the byte count is evaluated here, each time the
             * declaration is reached (C99 6.7.7p3), into a hidden slot; no storage. */
            int bytes = gen_dim_product(s->var->ty);
            if (!v->vla_bytes_slot)
                v->vla_bytes_slot = ir_new_slot(curf, 4, 4) + 1;
            if (!vscopes || vscopes->blk != vcurblk || vscopes->nop) {
                /* the typedef's identifier has a variably
                 * modified type, so a jump may not enter its scope: a scope that saves
                 * no sp, for the checks below alone */
                struct VScope *ts = xcalloc(1, sizeof *ts);
                ts->next = vscopes;
                ts->blk = vcurblk;
                ts->depth = vdepth;
                ts->line = s->tok ? s->tok->line : 0;
                ts->col = s->tok ? s->tok->col : 0;
                ts->nop = 1;
                ts->slot = -1;
                ts->allnext = allvscopes;
                allvscopes = ts;
                vscopes = ts;
            }
            IrInst *sl = em(IR_SLOT);
            sl->d = ir_new_vreg(curf);
            sl->slot = v->vla_bytes_slot - 1;
            IrInst *st = em(IR_STORE);
            st->a = sl->d;
            st->b = bytes;
            st->size = 4;
            return;
        }
        if (has_vla_dim(s->var->ty) && v->is_local) { /* a VLA: sp moves, and the base and the byte count go to hidden slots */
            if (!vscopes || vscopes->blk != vcurblk || vscopes->nop) { /* the list's first VLA saves sp
            (a typedef's scope at the head saved no sp) */
                struct VScope *sc = xcalloc(1, sizeof *sc);
                sc->next = vscopes;
                sc->blk = vcurblk;
                sc->depth = vdepth;
                sc->line = s->tok->line;
                sc->col = s->tok->col;
                sc->slot = ir_new_slot(curf, 4, 4);
                sc->allnext = allvscopes;
                allvscopes = sc;
                IrInst *g = em(IR_GETSP);
                g->d = ir_new_vreg(curf);
                IrInst *sl = em(IR_SLOT);
                sl->d = ir_new_vreg(curf);
                sl->slot = sc->slot;
                IrInst *st = em(IR_STORE);
                st->a = sl->d;
                st->b = g->d;
                st->size = 4;
                vscopes = sc;
            }
            int bytes = gen_dim_product(s->var->ty);
            IrInst *g = em(IR_GETSP);
            g->d = ir_new_vreg(curf);
            IrInst *sub = em(IR_SUB);
            sub->d = ir_new_vreg(curf);
            sub->a = g->d;
            sub->b = bytes;
            int mask = gen_const(-4); /* the const must be defined before its read */
            IrInst *al = em(IR_AND);
            al->d = ir_new_vreg(curf);
            al->a = sub->d;
            al->b = mask; /* the stack stays 4-aligned */
            IrInst *ss = em(IR_SETSP);
            ss->a = al->d;
            ss->imm = 1; /* a VLA's allocation; isel keeps the outgoing words below it */
            if (!s->var->vla_base_slot) {
                s->var->vla_base_slot = ir_new_slot(curf, 4, 4) + 1;
                s->var->vla_bytes_slot = ir_new_slot(curf, 4, 4) + 1;
            }
            IrInst *sl = em(IR_SLOT);
            sl->d = ir_new_vreg(curf);
            sl->slot = s->var->vla_base_slot - 1;
            IrInst *st = em(IR_STORE);
            st->a = sl->d;
            st->b = al->d;
            st->size = 4;
            sl = em(IR_SLOT);
            sl->d = ir_new_vreg(curf);
            sl->slot = s->var->vla_bytes_slot - 1;
            st = em(IR_STORE);
            st->a = sl->d;
            st->b = bytes;
            st->size = 4;
            return;
        }
        if (v->is_local) {
            IrInst *sl = em(IR_SLOT);
            sl->d = ir_new_vreg(curf);
            sl->slot = s->var->slot;
            addr = sl->d;
        } else {
            IrInst *ig = em(IR_GLOBAL);
            ig->d = ir_new_vreg(curf);
            ig->sym = v->name;
            addr = ig->d;
        }
        if (s->init_tree) { /* the initializer's tree */
            if (is_scalar(s->var->ty)) /* a scalar's `= {v}` is a plain store */
                gen_store(addr, s->init_tree->has_val /* folded at parse time */
                    ? gen_const_t(s->init_tree->sval, s->var->ty)
                    : gen_init_value(s->init_tree->expr, s->var->ty), s->var->ty);
            else
                gen_init_tree(addr, s->init_tree);
            return;
        }
        return;
    }
    case ND_EXPR_STMT:
        gen(s->lhs);
        return;
    case ND_BLOCK: {
        Node *saved_blk = vcurblk;
        int saved_depth = vdepth;
        vcurblk = s;
        vdepth++;
        for (Node *st = s->body; st; st = st->next)
            gen_stmt(st);
        vla_restore(vdepth); /* leaving the list frees its VLAs */
        vcurblk = saved_blk;
        vdepth = saved_depth;
        return;
    }
    case ND_IF: {
        int c = to_cond(gen(s->cond), s->cond->ty);
        Block *bt = ir_new_block(curf), *bj = ir_new_block(curf);
        IrInst *i = em(IR_BR);
        i->a = c;
        i->target = bt;
        i->target2 = s->els ? NULL : bj;
        cur = place(bt);
        gen_stmt(s->then);
        if (!(cur->last && ir_is_terminator(cur->last->op)))
            em(IR_JMP)->target = bj;
        cur = place(bj);
        if (s->els) {
            Block *be = ir_new_block(curf);
            i->target2 = be;
            cur = place(be);
            gen_stmt(s->els);
            if (!(cur->last && ir_is_terminator(cur->last->op)))
                em(IR_JMP)->target = bj;
            cur = place(bj);
        }
        return;
    }
    case ND_WHILE: { /* rotated, the condition is tested at the bottom:
                      * jump bc; bb: S, jump bc; bc: c, br c bb bx; bx */
        Block *bb = ir_new_block(curf), *bc = ir_new_block(curf), *bx = ir_new_block(curf);
        em(IR_JMP)->target = bc;
        enter_loop(bx, bc);
        cur = place(bb);
        gen_stmt(s->body);
        em(IR_JMP)->target = bc;
        cur = place(bc);
        int c = to_cond(gen(s->cond), s->cond->ty);
        IrInst *i = em(IR_BR);
        i->a = c;
        i->target = bb;
        i->target2 = bx;
        leave_loop();
        cur = place(bx);
        return;
    }
    case ND_DO: {
        Block *bb = ir_new_block(curf), *bc = ir_new_block(curf), *bx = ir_new_block(curf);
        em(IR_JMP)->target = bb;
        enter_loop(bx, bc);
        cur = place(bb);
        gen_stmt(s->body);
        em(IR_JMP)->target = bc;
        cur = place(bc);
        int c = to_cond(gen(s->cond), s->cond->ty);
        IrInst *i = em(IR_BR);
        i->a = c;
        i->target = bb;
        i->target2 = bx;
        leave_loop();
        cur = place(bx);
        return;
    }
    case ND_FOR: {
        if (s->init) {
            if (s->init->kind == ND_INIT) /* the for declaration's slots */
                for (Node *st = s->init; st; st = st->next)
                    gen_stmt(st);
            else
                gen(s->init);
        }
        Block *bb = ir_new_block(curf), *bi = ir_new_block(curf), *bc = ir_new_block(curf),
              *bx = ir_new_block(curf);
        em(IR_JMP)->target = bc;
        enter_loop(bx, bi);
        cur = place(bb);
        gen_stmt(s->body);
        em(IR_JMP)->target = bi;
        cur = place(bi);
        if (s->inc)
            gen(s->inc);
        em(IR_JMP)->target = bc;
        cur = place(bc);
        if (s->cond) { /* the condition is tested at the bottom:
                        * jump bc; bb: S, jump bi; bi: N, jump bc;
                        * bc: c, br c bb bx (or jump bb); bx */
            int c = to_cond(gen(s->cond), s->cond->ty);
            IrInst *i = em(IR_BR);
            i->a = c;
            i->target = bb;
            i->target2 = bx;
        } else
            em(IR_JMP)->target = bb;
        leave_loop();
        cur = place(bx);
        return;
    }
    case ND_BREAK: {
        int ld = loops ? loops->depth : -1;
        int sd = switches ? switches->depth : -1;
        if (!loops && !switches)
            fatal("internal error: break outside a loop or switch");
        if (sd > ld) /* the break leaves scopes deeper than the switch */
            vla_restore(switches->vdepth + 1);
        else if (loops)
            vla_restore(loops->vdepth + 1);
        em(IR_JMP)->target = sd > ld ? switches->exit : loops->br;
        return;
    }
    case ND_CONTINUE:
        if (!loops)
            fatal("internal error: continue outside a loop");
        vla_restore(loops->vdepth + 1);
        em(IR_JMP)->target = loops->cont;
        return;
    case ND_RETURN: {
        int v = -1;
        if (s->lhs) {
            v = gen(s->lhs);
            if (s->lhs->ty->kind == TY_STRUCT || s->lhs->ty->kind == TY_UNION) {
                /* the value is copied to the address in the hidden slot, and
                 * that address is returned */
                IrInst *sl = em(IR_SLOT);
                sl->d = ir_new_vreg(curf);
                sl->slot = ret_slot;
                int addr = gen_load(sl->d, ty_int, 0);
                IrInst *mc = em(IR_MEMCPY);
                mc->a = addr;
                mc->b = v;
                mc->imm = s->lhs->ty->size;
                mc->size = s->lhs->ty->align > 4 ? 4 : s->lhs->ty->align;
                em(IR_RET)->a = addr;
                return;
            }
            if (curf->returns_value && s->lhs->ty != curret && /* C99 6.9.1p3: the
                returned value converts to the function's return type; "return x;"
                with x a double and the type long was returning the raw bits */
                s->lhs->ty->kind != TY_BOOL)
                v = cast_to(v, s->lhs->ty, curret);
        } else if (curf->returns_value) {
            IrInst *i = em(IR_CONST);
            i->d = new_dreg(curret); /* the return type's width */
            i->imm = 0;
            v = i->d;
        }
        em(IR_RET)->a = v; /* a wide a is split by legalize */
        return;
    }
    case ND_SWITCH: {
        int v = gen(s->cond);
        struct CRef *c;
        for (c = (struct CRef *)s->args; c; c = c->next) {
            c->n->block = ir_new_block(curf); /* the label's block */
            if (c->n->kind == ND_CASE) /* the compare block, cases only */
                c->n->cblock = ir_new_block(curf);
        }
        Block *bx = ir_new_block(curf); /* the exit: after the body */
        Block *bd = NULL;
        for (c = (struct CRef *)s->args; c; c = c->next)
            if (c->n->kind == ND_DEFAULT)
                bd = c->n->block;
        struct SwitchCtx *sc = xcalloc(1, sizeof *sc);
        sc->outer = switches;
        sc->v = v;
        sc->vty = s->cond->ty;
        sc->cases = (struct CRef *)s->args;
        sc->exit = bx;
        sc->def = bd;
        sc->depth = ++break_depth;
        sc->vdepth = vdepth;
        switches = sc;
        /* 6.8.4.2p2 -- the dispatch jumps straight to a case or default:
         * a label in the body's own list after a VLA declaration there sits
         * inside the declaration's scope and the jump would skip the
         * allocation. Checked on the tree, before the pruning below removes
         * the statements the dispatch does not reach. also in blocks
         * nested inside the body, and a position, not a line, decides "after". */
        if (s->args && s->body && s->body->kind == ND_BLOCK)
            vla_case_walk(s->body->body, 0, 0);
        if (s->body && s->body->kind == ND_BLOCK) {
            /* the dispatch is at the switch, before the body (C99 6.8.4.2): the
             * statements ahead of the first label, and every statement when
             * there is no label at all, are only reachable by falling through
             * from an earlier label, and there is none: they are dead */
            if (s->args) {
                switch_chain(sc); /* leaves cur at the last compare block, a terminator;
                                    the first label's lowering continues the flow there */
                Node **p = &s->body->body;
                while (*p && (*p)->kind != ND_CASE && (*p)->kind != ND_DEFAULT) {
                    if (stmt_has_label(*p)) /* dispatch lands in it: keep it */
                        break;
                    *p = (*p)->next;
                }
                if (*p)
                    s->body->body = *p;
            } else {
                s->body->body = NULL;
            }
        }
        gen_stmt(s->body);
        if (!(cur->last && ir_is_terminator(cur->last->op)))
            em(IR_JMP)->target = bx;
        switches = sc->outer;
        cur = place(bx);
        return;
    }
    case ND_CASE:
    case ND_DEFAULT: {
        switch_chain(switches); /* the dispatch, at the first case, or already at the switch */
        if (cur != s->block && !(cur->last && ir_is_terminator(cur->last->op)))
            em(IR_JMP)->target = s->block;
        cur = place(s->block);
        if (s->body && (s->body->kind == ND_CASE || s->body->kind == ND_DEFAULT))
            em(IR_JMP)->target = s->body->block; /* stacked labels: case a: case b: stmt */
        gen_stmt(s->body);
        return;
    }
    case ND_LABEL: {
        struct LabelVla *lv = xcalloc(1, sizeof *lv);
        lv->tok = s->tok;
        lv->depth = vdepth;
        lv->line = s->tok->line;
        lv->col = s->tok->col;
        lv->next = lvlas;
        lvlas = lv;
        /* a label at the head of an empty block reuses it, so the block
         * can't fall through into whatever was laid down after it */
        Block *lb = cur->first ? ir_new_block(curf) : cur;
        label_set_block(curobj, s->tok, lb);
        if (lb != cur && !(cur->last && ir_is_terminator(cur->last->op)))
            em(IR_JMP)->target = lb;
        cur = place(lb);
        gen_stmt(s->body);
        return;
    }
    case ND_GOTO: {
        IrInst *j = em(IR_JMP); /* target filled in lower_func */
        struct PGoto *pg = xcalloc(1, sizeof *pg);
        pg->jmp = j;
        pg->tok = s->tok;
        pg->vs = vscopes;
        pg->next = pgotos;
        pgotos = pg;
        cur = ir_new_block(curf); /* the block after the goto, like after return */
        return;
    }
    default:
        break;
    }
    error_at(s->tok, "cannot lower this statement");
}

static void lower_func(Obj *f) {
    int internal = f->is_static || (f->all_inline && !f->has_extern); /* C99 6.7.4p7 */
    if (!f->is_static && internal) {
        /* the all-`inline` function's private copy gets a name of its own,
         * so an address reference (ext_name, C99 6.2.2p5) names the external definition
         * the object does not define; calls here keep the private copy. */
        f->ext_name = f->name;
        char *nn = xmalloc(24 + strlen(f->name));
        snprintf(nn, 25 + strlen(f->name), "__ti_%s", f->name);
        f->name = nn;
    }
    IrFunc *ifn = ir_new_func(prog, f->name);
    ifn->is_static = internal; /* no .global */
    curret = f->ty->base; /* the return type (a value's width) */
    int structret = f->ty->base->kind == TY_STRUCT || f->ty->base->kind == TY_UNION;
    ifn->returns_value = f->ty->base != ty_void;
    ifn->is_variadic = f->ty->is_variadic; /* ', ...' */
    curf = ifn;
    curobj = f;
    cur = ir_new_block(ifn);
    ret_slot = -1;
    if (structret) /* the hidden first parameter's slot holds the address */
        ret_slot = ir_new_slot(ifn, 4, 4);
    /* Every local gets a slot; parameters are locals like any other.
     * A struct or union parameter gets 4 bytes that hold the address
     * of the caller's copy. */
    for (Obj *o = f->locals; o; o = o->next)
        if (o->is_byref)
            o->slot = ir_new_slot(ifn, 4, 4);
        else
            o->slot = ir_new_slot(ifn, o->ty->size, o->ty->align);
    /* f->params is the head of f->locals; body locals are chained on after
     * the parameters, so the type says how many there really are.
     * A struct or union return has one more parameter, first. */
    /* a K&R definition's type carries its declared parameter types and
     * count (parse.c fills them from the declaration list, before the body's
     * locals chain onto f->params), so the count below is right for both. */
    int nparams = f->ty->nparams + (structret ? 1 : 0);
    if (nparams) {
        ifn->nparams = nparams;
        ifn->params = xcalloc((size_t)nparams, sizeof *ifn->params);
        int i = 0;
        if (structret) {
            int v = ifn->params[i++] = ir_new_vreg(ifn);
            IrInst *sl = em(IR_SLOT);
            sl->d = ir_new_vreg(ifn);
            sl->slot = ret_slot;
            IrInst *st = em(IR_STORE);
            st->a = sl->d;
            st->b = v;
            st->size = 4;
        }
        for (Obj *o = f->params; o && i < nparams; o = o->next, i++) {
            int v = ifn->params[i] = is_ll(o->ty) ? ir_new_vreg64(ifn) : ir_new_vreg(ifn); /* wide parameters */
            IrInst *sl = em(IR_SLOT);
            sl->d = ir_new_vreg(ifn);
            sl->slot = o->slot;
            IrInst *st = em(IR_STORE);
            st->a = sl->d;
            st->b = v;
            st->size = o->is_byref ? 4 : o->ty->size; /* (1, 2 or 4; 4) */
        }
    }
    for (Obj *o = f->params; o; o = o->next)
        if (o->vla_bound)
            gen(o->vla_bound); /* a VLA parameter's bound runs at entry */
    vscopes = NULL;
    allvscopes = NULL;
    vcurblk = f->body;
    vdepth = 0;
    for (Node *s = f->body->body; s; s = s->next)
        gen_stmt(s);
    for (struct PGoto *pg = pgotos; pg; pg = pg->next) {
        pg->jmp->target = label_block(curobj, pg->tok);
        /* a goto leaves the scopes of the VLAs declared after the label:
         * splice the restore of the outermost such scope in before the jump */
        int d_t = 0, l_t = 0, l_c = 0, slot = -1;
        for (struct LabelVla *lv = lvlas; lv; lv = lv->next)
            if (lv->tok->len == pg->tok->len && /* the spelling, not the token object */
                !memcmp(lv->tok->loc, pg->tok->loc, (size_t)lv->tok->len))
                d_t = lv->depth, l_t = lv->line, l_c = lv->col;
        /* 6.8.6.1p1 -- the label must not sit inside the scope of a VLA
         * the goto's own position is not inside (pg->vs, the scopes live there).
         * "after" is a position, not a line (a one-line program is not exempt)
         * and the scope may be deeper than the VLA's own block. */
        for (struct VScope *sc = allvscopes; sc; sc = sc->allnext) {
            int after = l_t > sc->line || (l_t == sc->line && l_c > sc->col);
            int in_label = d_t >= sc->depth && after;
            int in_goto = 0;
            for (struct VScope *act = pg->vs; act; act = act->next)
                if (act == sc)
                    in_goto = 1;
            if (in_label && !in_goto)
                error_at(pg->tok, "jump into the scope of a variably modified type");
        }
        for (struct VScope *sc = pg->vs; sc; sc = sc->next) { /* innermost first */
            if (sc->nop) /* a typedef's scope saved no sp */
                continue;
            if (!(d_t >= sc->depth &&
                  (l_t > sc->line || (l_t == sc->line && l_c > sc->col))))
                slot = sc->slot; /* the last failing one is the outermost */
        }
        if (slot >= 0)
            vla_restore_before(pg->jmp, slot);
    }
    for (struct LabelVla *lv = lvlas; lv;) {
        struct LabelVla *nx = lv->next;
        free(lv);
        lv = nx;
    }
    lvlas = NULL;
    pgotos = NULL;
    if (!cur->last || !ir_is_terminator(cur->last->op)) {
        IrInst *i = em(IR_CONST);
        i->d = new_dreg(curret); /* the return type's width */
        i->imm = 0;
        em(IR_RET)->a = ifn->returns_value ? i->d : -1;
    }
}

/* Peephole on the finished IR, matching what gcc -O0 folds at compile time:
 *  (1) const OP const is folded to a single const (bitwise ops and shifts never
 *      overflow; comparisons of two ints are exact);
 *  (2) a signed comparison against const 0 whose operand is `x + x`, or
 *      `c * (x + x)` with c a 0/1 value (a comparison's result), compares x
 *      itself: the 0/1 multiply is exact (0 or x+x), and a 32-bit x + x has
 *      x's sign whenever it does not overflow, and gcc takes x's sign when it
 *      does (the overflow is undefined). A vreg here is a definition seen
 *      earlier in the same block. */
static int p_eqval(IrInst **defs, int x, int y, int depth) {
    if (x == y) return 1;
    if (depth <= 0) return 0;
    IrInst *dx = x >= 0 && x < curf->nvregs ? defs[x] : 0;
    IrInst *dy = y >= 0 && y < curf->nvregs ? defs[y] : 0;
    if (!dx || !dy || dx->op != dy->op) return 0;
    switch (dx->op) {
    case IR_CONST:  return dx->imm == dy->imm;
    case IR_SLOT:   return dx->slot == dy->slot;
    case IR_GLOBAL: return dx->sym == dy->sym;
    case IR_LOAD:
        return dx->imm == dy->imm && dx->size == dy->size &&
               dx->is_signed == dy->is_signed && p_eqval(defs, dx->a, dy->a, depth - 1);
    case IR_SEXT:
    case IR_ZEXT:   return dx->size == dy->size && p_eqval(defs, dx->a, dy->a, depth - 1);
    case IR_COPY:   return p_eqval(defs, dx->a, dy->a, depth - 1);
    default:        return 0;
    }
}

static int p_is01(IrInst **defs, int v) {
    IrInst *d = v >= 0 && v < curf->nvregs ? defs[v] : 0;
    if (!d) return 0;
    return d->op == IR_EQ || d->op == IR_NE || d->op == IR_LTS || d->op == IR_LES ||
           d->op == IR_LTU || d->op == IR_LEU;
}

/* 1 if m's result vreg is read only by use (not counting m itself) */
static int p_usedonly(IrFunc *f, IrInst *m, IrInst *use) {
    for (Block *b = f->blocks; b; b = b->next)
        for (IrInst *j = b->first; j; j = j->next)
            if (j != m && (j->a == m->d || j->b == m->d) && j != use)
                return 0;
    return 1;
}

/* the self-add behind v: 1 if v is x + x, or c * (x + x) with c a 0/1 value
 * (whose result then must be used only by use), and *out = x and *mid = the
 * ADD (for a plain add) or the MUL (to be edited); else 0 */
static int p_selfadd(IrInst **defs, int v, IrInst *use, int *out, IrInst **mid) {
    IrInst *d = v >= 0 && v < curf->nvregs ? defs[v] : 0;
    if (!d) return 0;
    if (d->op == IR_ADD) {
        if (p_eqval(defs, d->a, d->b, 4))
            { *out = d->a; *mid = d; return 1; }
        return 0;
    }
    if (d->op == IR_MUL) {
        int t = -1;
        if (p_is01(defs, d->a)) t = d->b;
        else if (p_is01(defs, d->b)) t = d->a;
        if (t >= 0 && t < curf->nvregs) {
            IrInst *d2 = defs[t];
            if (d2 && d2->op == IR_ADD && p_eqval(defs, d2->a, d2->b, 4) &&
                p_usedonly(curf, d, use))
                { *out = d2->a; *mid = d; return 1; }
        }
    }
    return 0;
}

static void peephole(IrProgram *p) {
    for (IrFunc *f = p->funcs; f; f = f->next) {
        curf = f;
        /* one entry per virtual register of this function (a big traced
         * program can far exceed any fixed array) */
        IrInst **defs = xcalloc(f->nvregs ? f->nvregs : 1, sizeof *defs);
        for (Block *b = f->blocks; b; b = b->next) {
            for (IrInst *i = b->first; i; i = i->next) {
                int a = i->a, bnd = i->b, d = i->d;
                int32_t va = 0, vb = 0;
                int ca = a >= 0 && a < f->nvregs ? (defs[a] && defs[a]->op == IR_CONST) : 0;
                int cb = bnd >= 0 && bnd < f->nvregs ? (defs[bnd] && defs[bnd]->op == IR_CONST) : 0;
                if (ca) va = defs[a]->imm;
                if (cb) vb = defs[bnd]->imm;
                /* a wide register: no folding; legalize splits the instruction. */
                if ((d >= 0 && d < f->nvregs && f->wide && f->wide[d]) ||
                    (a >= 0 && a < f->nvregs && f->wide && f->wide[a]) ||
                    (bnd >= 0 && bnd < f->nvregs && f->wide && f->wide[bnd])) {
                    if (d >= 0 && d < f->nvregs)
                        defs[d] = i;
                    continue;
                }
                if (i->d >= 0 && (ca || cb) && (ca && cb)) {
                    /* the target wraps; do the wrap in unsigned (UBSan) */
                    uint32_t u = (uint32_t)va, w = (uint32_t)vb, ru;
                    switch (i->op) {
                    case IR_ADD:  ru = u + w; break;
                    case IR_SUB:  ru = u - w; break;
                    case IR_MUL:  ru = u * w; break;
                    case IR_AND:  ru = u & w; break;
                    case IR_OR:   ru = u | w; break;
                    case IR_XOR:  ru = u ^ w; break;
                    case IR_SHL:  ru = u << (w & 31); break;
                    case IR_SHR:  ru = u >> (w & 31); break;
                    case IR_EQ:   ru = va == vb; break;
                    case IR_NE:   ru = va != vb; break;
                    case IR_LTS:  ru = va < vb; break;
                    case IR_LES:  ru = va <= vb; break;
                    case IR_LTU:  ru = u < w; break;
                    case IR_LEU:  ru = u <= w; break;
                    default:      continue; /* not a foldable op */
                    }
                    if (i->op == IR_SAR) /* arithmetic shift: signed, no overflow */
                        i->imm = va >> (w & 31);
                    else
                        i->imm = (int32_t)ru;
                    i->op = IR_CONST; i->a = i->b = -1;
                    if (d >= 0 && d < f->nvregs) defs[d] = i;
                    continue;
                }
                /* (C & F) >>s S is 0 when 0 <= C < 2^S; gcc folds it away */
                if ((i->op == IR_SAR || i->op == IR_SHR) && cb && bnd >= 0 &&
                    vb < 32 &&
                    (i->a >= 0 && i->a < f->nvregs && defs[i->a]) &&
                    defs[i->a]->op == IR_AND &&
                    defs[i->a]->a < f->nvregs &&
                    (defs[defs[i->a]->a] && defs[defs[i->a]->a]->op == IR_CONST) &&
                    defs[defs[i->a]->a]->imm >= 0 &&
                    ((uint32_t)defs[defs[i->a]->a]->imm >> vb) == 0) {
                    i->op = IR_CONST; i->imm = 0; i->a = i->b = -1;
                    if (d >= 0 && d < f->nvregs) defs[d] = i;
                    continue;
                }
                /* signed comparison against const 0 of x + x (behind a 0/1
                 * multiply): compare x instead */
                if (i->op == IR_LTS || i->op == IR_LES || i->op == IR_EQ || i->op == IR_NE) {
                    int zero = -1, v = -1;
                    int az = a >= 0 && a < f->nvregs && defs[a] &&
                             defs[a]->op == IR_CONST && defs[a]->imm == 0;
                    int bz = bnd >= 0 && bnd < f->nvregs && defs[bnd] &&
                             defs[bnd]->op == IR_CONST && defs[bnd]->imm == 0;
                    if (az) zero = a, v = bnd;
                    else if (bz) zero = bnd, v = a;
                    int base = -1;
                    IrInst *mid = 0;
                    if (v >= 0 && p_selfadd(defs, v, i, &base, &mid)) {
                        if (mid->op == IR_ADD) {
                            /* compare x instead of x + x */
                            if (zero == a) i->b = base; else i->a = base;
                        } else {
                            /* c * (x + x) becomes c * x (c is 0/1, exact) */
                            if (p_is01(defs, mid->a)) mid->b = base; else mid->a = base;
                        }
                    }
                }
                if (d >= 0 && d < f->nvregs) defs[d] = i;
            }
        }
    }
}

/* the file's objects to IR: its functions with bodies, and its globals. A prototype
 * without a definition and a pure `extern` declaration are not emitted; a name that
 * nothing defines is the linker's error. */
IrProgram *lower(Obj *objs) {
    prog = xcalloc(1, sizeof *prog);
    for (Obj *o = objs; o; o = o->next) {
        if (o->is_function) {
            if (o->is_definition)
                lower_func(o);
        } else if (o->is_definition || !o->is_extern) {
            /* a global: an IrGlobal with its initial bytes, if any */
            IrGlobal *g = xcalloc(1, sizeof *g);
            g->name = o->name;
            g->is_static = o->is_static;
            g->size = o->ty->size;
            g->align = o->ty->align;
            g->init = o->init;
            g->relocs = o->relocs;
            IrGlobal **p = &prog->globals;
            while (*p)
                p = &(*p)->next;
            *p = g;
        }
    }
    peephole(prog);
    return prog;
}
