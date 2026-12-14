/* isel.c: the first back-end pass.
 * The MIR in physical registers, but the vregs' words and the IR's
 * slots are frame objects (read [fH+0] r14 rX, write [fH+0] r14 rX, M_ADDR for
 * the slots); the frame pass gives them their offsets and makes the prologue. */
#include "b32cc.h"
#include "mir.h"
#include <stdlib.h>
#include <string.h>

/* The value of vreg v into reg: a copy the local allocator keeps in registers when it can */
static void load_vreg(MBlock *b, int v, int reg) {
    mfunc_inst2(b, M_COPY, mop_preg(reg), mop_vreg(v));
}

/* The MIR op of the binary ops, in the order of the IR ops. */
static MOp bin_op(IrOp op) {
    static const MOp n[] = {[IR_ADD] = M_ADD, [IR_SUB] = M_SUB, [IR_MUL] = M_MULTS,
                            [IR_DIVS] = M_DIVS, [IR_DIVU] = M_DIVU, [IR_MODS] = M_MODS,
                            [IR_MODU] = M_MODU, [IR_MULHU] = M_MULTUHI, [IR_AND] = M_AND,
                            [IR_OR] = M_OR, [IR_XOR] = M_XOR, [IR_SHL] = M_SHIFTL,
                            [IR_SHR] = M_SHIFTR, [IR_SAR] = M_SHIFTRS};
    return n[op];
}

/* The pseudo for the four two-instruction comparisons (LTS and LTU are a plain slt or sltu) */
static MOp cmp_pseudo(IrOp op) {
    static const MOp n[] = {[IR_EQ] = M_EQ, [IR_NE] = M_NE, [IR_LES] = M_LES, [IR_LEU] = M_LEU};
    return n[op];
}

/* the branch that takes a compare:
 * m_brXX a b T F goes to T when a XX b. 0 when op is no compare. */
static int cmp_br(IrOp op) {
    static const MOp n[] = {[IR_EQ] = M_BREQ, [IR_NE] = M_BRNE, [IR_LTS] = M_BRLTS,
                            [IR_LES] = M_BRLES, [IR_LTU] = M_BRLTU, [IR_LEU] = M_BRLEU};
    return op >= IR_EQ && op <= IR_LEU ? n[op] : 0;
}

/* a compare goes into the branch when the IR_BR that reads its result is
 * the next thing but for IR_COPYs that write neither a, b nor d */
static int fuse_ok(IrInst *next, int a, int b, int d) {
    for (IrInst *j = next; j; j = j->next) {
        if (j->op == IR_BR)
            return j->a == d;
        if (j->op != IR_COPY || j->d == a || j->d == b || j->d == d)
            return 0;
    }
    return 0;
}

/* a fused compare's operands, until its IR_BR comes */
typedef struct Fus {
    MOp op; /* 0 when the vreg is no fused compare */
    int a, b;
} Fus;

/* which vregs are constants. A vreg with exactly one definition, and that
 * definition an IR_CONST, is a constant with that value. */
typedef struct Consts {
    char *is; /* the count of a vreg's definitions (saturated at 127) */
    int *val; /* a constant's value */
} Consts;

/* a constant that fits in 16 bits (B32P4 sign-extends the ALU's immediate) */
static int fits16(const Consts *k, int v) {
    return k->is[v] == 1 && k->val[v] >= -32768 && k->val[v] <= 32767;
}

/* the operand for vreg v: r0 when v is the constant 0; a 16-bit immediate
 * when imm_ok and v is a small constant; otherwise the vreg. */
static MOperand src(const Consts *k, int v, int imm_ok) {
    if (k->is[v] == 1) {
        if (k->val[v] == 0)
            return mop_preg(0);
        if (imm_ok && fits16(k, v))
            return mop_imm(k->val[v]);
    }
    return mop_vreg(v);
}

/* the position of block t among f's blocks (in block order) */
static int block_index(const IrFunc *f, Block *t) {
    int k = 0;
    for (Block *b = f->blocks; b && b != t; b = b->next)
        k++;
    return k;
}

/* The MIR of the function, in physical registers. The first block is the entry,
 * its label the C_name line (the prologue); the blocks' labels are L<id>. */
MFunc *isel_func(const IrFunc *f) {
    mem_tag(MEM_MIR); /* what isel and the passes below it allocate */
    /* The outgoing words: a normal call keeps its first four in the registers, a variadic
     * one puts every word on the stack; the frame pass makes the frame's size from this. */
    int maxargs = 0;
    for (Block *b = f->blocks; b; b = b->next)
        for (IrInst *i = b->first; i; i = i->next) {
            if (i->op != IR_CALL && i->op != IR_CALLI)
                continue;
            int words = i->is_variadic ? i->nargs : (i->nargs > 4 ? i->nargs - 4 : 0);
            if (words > maxargs)
                maxargs = words;
        }

    /* the constants. Count the definitions: the parameters and every IR
     * instruction's writes; a vreg written once, by an IR_CONST, is that constant. */
    /* the reads of each vreg, counted in the walk below; the dead call
     * results and the fused compare both look at nuse[d] */
    int *nuse = xcalloc(f->nvregs + 1, sizeof *nuse);
    int *ndef = xcalloc(f->nvregs + 1, sizeof *ndef); /* the writes, in the same walk */
    Fus *fus = xcalloc(f->nvregs + 1, sizeof *fus);
    Consts cnst = {0};
    cnst.is = xcalloc(f->nvregs + 1, sizeof *cnst.is);
    cnst.val = xcalloc(f->nvregs + 1, sizeof *cnst.val);
    for (int j = 0; j < f->nparams; j++) /* a parameter is a definition, but no IR_CONST */
        if (f->params[j] >= 0)
            cnst.is[f->params[j]] = 127;
    {
        int nmax = 0;
        for (Block *cb = f->blocks; cb; cb = cb->next)
            for (IrInst *i = cb->first; i; i = i->next)
                if (i->nargs > nmax)
                    nmax = i->nargs;
        int small_reads[64];
        int *reads = nmax + 4 <= 64 ? small_reads : xcalloc(nmax + 4, sizeof *reads);
        int nr;
        for (Block *cb = f->blocks; cb; cb = cb->next)
            for (IrInst *i = cb->first; i; i = i->next) {
                int writes[2], nw;
                ir_inst_regs(i, writes, &nw, reads, &nr);
                for (int j = 0; j < nr; j++)
                    nuse[reads[j]]++;
                for (int j = 0; j < nw; j++)
                    ndef[writes[j]]++;
                if (i->op == IR_CONST && nw == 1)
                    cnst.val[writes[0]] = (int)i->imm;
                for (int j = 0; j < nw; j++)
                    /* an IR_CONST write counts; any other write rules the vreg out */
                    cnst.is[writes[j]] = i->op != IR_CONST || cnst.is[writes[j]] >= 126 ? 127 : cnst.is[writes[j]] + 1;
            }
        if (reads != small_reads)
            free(reads);
    }

    MFunc *mf = mfunc_new(f->name);
    mf->nvregs = f->nvregs;
    /* The frame's objects: the homes (object v is the home of vreg v), then the IR's slots */
    mf->frame = xcalloc(1, sizeof *mf->frame);
    mf->frame->objs = xcalloc(f->nvregs + f->nslots, sizeof *mf->frame->objs);
    mf->frame->nobjs = f->nvregs + f->nslots;
    for (int v = 0; v < f->nvregs; v++)
        mf->frame->objs[v].size = mf->frame->objs[v].align = 4;
    for (int k = 0; k < f->nslots; k++) {
        mf->frame->objs[f->nvregs + k].size = f->slots[k].size;
        mf->frame->objs[f->nvregs + k].align = f->slots[k].align;
    }
    mf->nparams = f->nparams;
    mf->params = f->params;
    mf->is_variadic = f->is_variadic;
    mf->maxargs = maxargs;

    /* the entry: the C_name line; the prologue comes from the frame pass,
     * then the parameters' words */
    MBlock *b = mfunc_block(mf, format("C_%s", mf->name));
    /* a normal call's first four parameters in the registers; a variadic call's
     * every word, and a normal one's past the fourth, on the stack */
    for (int i = 0; i < f->nparams; i++)
        if (!f->is_variadic && i < 4)
            mfunc_inst2(b, M_COPY, mop_frame(f->params[i], 0), mop_preg(4 + i));
        else
            mfunc_inst2(b, M_ARG, mop_frame(f->params[i], 0), mop_imm(i));

    /* the result straight into the copy's destination. An instruction whose
     * only reader is a copy that follows it writes the variable itself, and the
     * copy is unlinked; the rest of isel then sees no copy to emit. */
    for (Block *cb = f->blocks; cb; cb = cb->next)
        for (IrInst *i = cb->first; i; i = i->next) {
            IrInst *c = i->next;
            if (!c || c->op != IR_COPY || c->a != i->d || i->d < 0)
                continue;
            if (nuse[i->d] != 1 || ndef[i->d] != 1 || i->d2 >= 0)
                continue; /* the copy must be the only reader, one writer, no high word */
            if (i->op == IR_CALL || i->op == IR_CALLI || i->op == IR_PHI)
                continue;
            if ((f->wide && f->wide[i->d]) || (f->wide && f->wide[c->d]))
                continue; /* a 64-bit register is two words */
            /* isel makes the ops below one machine instruction, which reads before
             * it writes, so writing the variable is safe when i reads it too */
            int writes[2], reads[4], nw, nr, rd = 0;
            ir_inst_regs(i, writes, &nw, reads, &nr);
            for (int j = 0; j < nr; j++)
                rd |= reads[j] == c->d;
            if (rd) {
                switch (i->op) {
                case IR_ADD: case IR_SUB: case IR_AND: case IR_OR: case IR_XOR:
                case IR_SHL: case IR_SHR: case IR_SAR: case IR_MUL: case IR_COPY:
                case IR_CONST: case IR_LOAD:
                    break;
                default:
                    continue;
                }
            }
            i->d = c->d;
            i->next = c->next; /* unlink the copy */
            if (cb->last == c)
                cb->last = i;
        }

    int nb = 0;
    for (Block *x = f->blocks; x; x = x->next)
        nb++;
    MBlock **mbs = xcalloc(nb, sizeof *mbs);
    int k = 0;
    for (Block *ib = f->blocks; ib; ib = ib->next) {
        b = mfunc_block(mf, format("L%d", ib->id));
        mbs[k++] = b;
    }
    k = 0;
    for (Block *ib = f->blocks; ib; ib = ib->next) {
        b = mbs[k];
        for (IrInst *i = ib->first; i; i = i->next) {
            switch (i->op) {
            case IR_CONST:
                mfunc_inst2(b, M_LOAD32, mop_imm((int)i->imm), mop_vreg(i->d));
                break;
            case IR_COPY:
                /* a constant goes straight into the destination; the
                 * constant's own load32 then has no use, and is dropped.
                 * Otherwise a vreg to a vreg; ralloc reads its home into r1
                 * and writes r1. */
                if (cnst.is[i->a] == 1)
                    mfunc_inst2(b, M_LOAD32, mop_imm(cnst.val[i->a]), mop_vreg(i->d));
                else
                    mfunc_inst2(b, M_COPY, mop_vreg(i->d), mop_vreg(i->a));
                break;
            case IR_SLOT: {
                /* the slot's address (the frame pass gives the object its offset) */
                mfunc_inst2(b, M_ADDR, mop_vreg(i->d), mop_frame(f->nvregs + i->slot, 0));
                break;
            }
            case IR_GLOBAL:
                mfunc_inst2(b, M_ADDR2REG, mop_sym(msym(mf, format("C_%s", i->sym))), mop_vreg(i->d));
                break;
            case IR_EQ: case IR_NE: case IR_LTS: case IR_LES: case IR_LTU: case IR_LEU:
                /* a compare the branch alone reads goes into the branch */
                if (cmp_br(i->op) && nuse[i->d] == 1 && fuse_ok(i->next, i->a, i->b, i->d)) {
                    fus[i->d].op = (MOp)cmp_br(i->op);
                    fus[i->d].a = i->a;
                    fus[i->d].b = i->b;
                    break;
                }
                if (i->op == IR_LTS || i->op == IR_LTU) {
                    /* a plain slt or sltu; sltu takes the constant in operand 1 */
                    MOp m = i->op == IR_LTS ? M_SLT : M_SLTU;
                    mfunc_inst3(b, m, src(&cnst, i->a, 0), src(&cnst, i->b, mops[m].role[1] == MR_SRC),
                                mop_vreg(i->d));
                } else {
                    /* the pseudos take a 16-bit constant in operand 2 (role[2]),
                     * as the table says; a and b swap for the commutative m_eq/m_ne
                     * when a fits and b doesn't. */
                    MOp m = cmp_pseudo(i->op);
                    int imm = mops[m].role[2] == MR_SRC;
                    int va = i->a, vb = i->b;
                    if (imm && (i->op == IR_EQ || i->op == IR_NE) &&
                        fits16(&cnst, va) && !fits16(&cnst, vb)) {
                        va = i->b;
                        vb = i->a;
                    }
                    mfunc_inst3(b, m, mop_vreg(i->d), src(&cnst, va, 0), src(&cnst, vb, imm));
                }
                break;
            case IR_ADD: case IR_SUB: case IR_MUL: case IR_MULHU: case IR_DIVS: case IR_DIVU:
            case IR_MODS: case IR_MODU: case IR_AND: case IR_OR: case IR_XOR: case IR_SHL:
            case IR_SHR: case IR_SAR: {
                /* a constant operand goes straight into the instruction; the table's
                 * role[1] == MR_SRC says which ops take it. For the commutative ops a
                 * 16-bit constant moves to operand 1 when b doesn't fit there. */
                MOp m = bin_op(i->op);
                int imm = mops[m].role[1] == MR_SRC;
                int va = i->a, vb = i->b;
                /* a multiply by a power of two is a shiftl: the ALU op has no
                 * late result, and the shift amount is an immediate (B32P4 wraps the
                 * same way for any sign of the operand, so shl is the multiply). */
                if (i->op == IR_MUL) {
                    uint32_t pv = 0;
                    int px = -1;
                    for (int s = 0; s < 2 && !pv; s++) {
                        uint32_t v = (uint32_t)cnst.val[s ? i->b : i->a];
                        if (cnst.is[s ? i->b : i->a] == 1 && v >= 2 && v <= 32768 &&
                            (v & (v - 1)) == 0) {
                            pv = v;
                            px = s ? i->a : i->b;
                        }
                    }
                    if (pv) {
                        int sh = 0;
                        while ((1u << sh) != pv)
                            sh++;
                        mfunc_inst3(b, M_SHIFTL, src(&cnst, px, 0), mop_imm(sh), mop_vreg(i->d));
                        break;
                    }
                }
                if (imm && (i->op == IR_ADD || i->op == IR_MUL || i->op == IR_AND ||
                            i->op == IR_OR || i->op == IR_XOR) &&
                    fits16(&cnst, va) && !fits16(&cnst, vb)) {
                    va = i->b;
                    vb = i->a;
                }
                mfunc_inst3(b, m, src(&cnst, va, 0), src(&cnst, vb, imm), mop_vreg(i->d));
                break;
            }
            case IR_SEXT: /* the low size bytes, sign-extended: shift to the top, arithmetic down */
                mfunc_inst3(b, M_SEXT, mop_vreg(i->d), mop_vreg(i->a), mop_imm(32 - 8 * (int)i->size));
                break;
            case IR_ZEXT: /* the low size bytes, zero-extended (one byte: and 255) */
                mfunc_inst3(b, M_ZEXT, mop_vreg(i->d), mop_vreg(i->a), mop_imm(i->size == 1 ? 0 : 16));
                break;
            case IR_NEG:
                mfunc_inst3(b, M_SUB, mop_preg(0), mop_vreg(i->a), mop_vreg(i->d));
                break;
            case IR_NOT:
                mfunc_inst2(b, M_NOT, mop_vreg(i->a), mop_vreg(i->d));
                break;
            case IR_LOAD: {
                MOp m = i->size == 1 ? (i->is_signed ? M_READB : M_READBU)
                                     : i->size == 2 ? (i->is_signed ? M_READH : M_READHU)
                                                    : M_READ;
                mfunc_inst3(b, m, mop_imm((int)i->imm), mop_vreg(i->a), mop_vreg(i->d));
                break;
            }
            case IR_STORE: {
                MOp m = i->size == 1 ? M_WRITEB : i->size == 2 ? M_WRITEH : M_WRITE;
                /* the stored value: write off base r0 for the constant 0 */
                mfunc_inst3(b, m, mop_imm((int)i->imm), mop_vreg(i->a), src(&cnst, i->b, 0));
                break;
            }
            case IR_MEMCPY: { /* a's bytes <- b's bytes, in units of i->size */
                int u = i->size; /* u is 1, 2, 4 or 8; the division below was a
                64-bit runtime call (divlu) on the model. The shift rounds toward
                zero exactly as C division does, for any sign of imm. */
                int n = (int)((i->imm >> (u == 8 ? 3 : u == 4 ? 2 : u == 2 ? 1 : 0)) +
                              ((i->imm < 0 && (i->imm & (u - 1))) ? 1 : 0));
                /* r1 and r2 straight, without the home dance: r1 may be live here */
                load_vreg(b, i->a, 1);
                load_vreg(b, i->b, 2);
                mfunc_inst2(b, M_MEMCPY, mop_imm(n), mop_imm(u)); /* expand numbers its loop label */
                break;
            }
            case IR_ZERO: { /* a's imm bytes = 0, in units of i->size */
                int u = i->size; /* as IR_MEMCPY above */
                int n = (int)((i->imm >> (u == 8 ? 3 : u == 4 ? 2 : u == 2 ? 1 : 0)) +
                              ((i->imm < 0 && (i->imm & (u - 1))) ? 1 : 0));
                load_vreg(b, i->a, 1);
                mfunc_inst2(b, M_ZERO, mop_imm(n), mop_imm(u));
                break;
            }
            case IR_CALL:
                for (int j = 0; j < i->nargs; j++) {
                    if (!i->is_variadic && j < 4)
                        mfunc_inst2(b, M_COPY, mop_preg(4 + j), mop_frame(i->args[j], 0));
                    else {
                        load_vreg(b, i->args[j], 1);
                        mfunc_inst3(b, M_WRITE, mop_imm(i->is_variadic ? 4 * j : 4 * (j - 4)),
                                    mop_preg(13), mop_preg(1)); /* every word at sp + 4*j */
                    }
                }
                mfunc_inst1(b, M_CALL, mop_sym(msym(mf, format("C_%s", i->sym))));
                /* a result nothing reads gets no copy; a void call has a
                 * result vreg in the IR, and its copy would read r1, which the
                 * callee never wrote */
                if (i->d >= 0 && nuse[i->d] > 0)
                    mfunc_inst2(b, M_COPY, mop_frame(i->d, 0), mop_preg(1));
                if (i->d2 >= 0 && nuse[i->d2] > 0) /* the high word, in r2 */
                    mfunc_inst2(b, M_COPY, mop_frame(i->d2, 0), mop_preg(2));
                break;
            case IR_CALLI: /* the callee's address in a, the call in r1 */
                for (int j = 0; j < i->nargs; j++) {
                    if (!i->is_variadic && j < 4)
                        mfunc_inst2(b, M_COPY, mop_preg(4 + j), mop_frame(i->args[j], 0));
                    else {
                        load_vreg(b, i->args[j], 1);
                        mfunc_inst3(b, M_WRITE, mop_imm(i->is_variadic ? 4 * j : 4 * (j - 4)),
                                    mop_preg(13), mop_preg(1)); /* every word at sp + 4*j */
                    }
                }
                load_vreg(b, i->a, 1);
                mfunc_inst0(b, M_CALLI);
                if (i->d >= 0 && nuse[i->d] > 0) /* as above */
                    mfunc_inst2(b, M_COPY, mop_frame(i->d, 0), mop_preg(1));
                if (i->d2 >= 0 && nuse[i->d2] > 0) /* the high word, in r2 */
                    mfunc_inst2(b, M_COPY, mop_frame(i->d2, 0), mop_preg(2));
                break;
            case IR_VASTART: { /* the address just past the named parameters' words */
                int W = 0; /* the named words, after legalization */
                for (int j = 0; j < f->nparams; j++)
                    W += (f->wide && f->wide[f->params[j]]) ? 2 : 1;
                mfunc_inst2(b, M_ARGADDR, mop_frame(i->d, 0), mop_imm(W)); /* d = that address */
                break;
            }
            case IR_GETSP: /* d = sp */
                mfunc_inst3(b, M_ADD, mop_preg(13), mop_imm(0), mop_vreg(i->d));
                break;
            case IR_SETSP: /* sp = a; dst is the last operand. a VLA's
                allocation (imm = 1) leaves the frame's outgoing words below the VLA:
                sp drops by 4*maxargs more, so the call's words never land in VLA data */
                mfunc_inst3(b, M_ADD, mop_vreg(i->a),
                            mop_imm(i->imm ? -4 * maxargs : 0), mop_preg(13));
                break;
            case IR_RET:
                if (i->a >= 0) load_vreg(b, i->a, 1);
                if (i->d2 >= 0) /* the high word of the 64-bit return, in r2 */
                    load_vreg(b, i->d2, 2);
                mfunc_inst0(b, M_RET);
                break;
            case IR_JMP:
                /* omit the jumps to the next block */
                if (ib->next != i->target) mfunc_inst1(b, M_JUMP, mop_block(mbs[block_index(f, i->target)]));
                break;
            case IR_BR:
                if (i->a >= 0 && fus[i->a].op) { /* the compare is in the branch */
                    mfunc_inst4(b, fus[i->a].op, src(&cnst, fus[i->a].a, 0), src(&cnst, fus[i->a].b, 0),
                                mop_block(mbs[block_index(f, i->target)]),
                                mop_block(mbs[block_index(f, i->target2)]));
                    break;
                }
                /* the branch reads the condition's vreg directly */
                mfunc_inst3(b, M_BR, mop_vreg(i->a), mop_block(mbs[block_index(f, i->target)]),
                            mop_block(mbs[block_index(f, i->target2)]));
                break;
            default:
                /* after legalize, no 64-bit op reaches emit */
                fatal("a 64-bit op reached emit");
            }
        }
        k++;
    }
    /* the load32 of a constant goes when nothing names it any more. Count,
     * per vreg, the operands that name it: the MO_VREG operands (not a load32's
     * own destination) and the MO_FRAME operands of a vreg (a home names it). */
    int *use = xcalloc(f->nvregs + 1, sizeof *use);
    for (MBlock *mb = mf->first; mb; mb = mb->next)
        for (MInst *in = mb->first; in; in = in->next)
            for (int j = 0; j < in->n_op; j++) {
                if (in->o[j].kind == MO_VREG) {
                    if (in->op != M_LOAD32)
                        use[in->o[j].v]++;
                } else if (in->o[j].kind == MO_FRAME && in->o[j].v < f->nvregs)
                    use[in->o[j].v]++;
            }
    for (MBlock *mb = mf->first; mb; mb = mb->next) {
        MInst **pp = &mb->first; /* unlink the unused load32s; free the
                                  * structs -- operand strings are shared with the
                                  * symbol table and rec is NULL until ra-check */
        while (*pp) {
            MInst *in = *pp;
            if (in->op == M_LOAD32 && cnst.is[in->o[1].v] == 1 && use[in->o[1].v] == 0) {
                MInst *nx = in->next;
                free(in);
                *pp = nx;
            } else
                pp = &in->next;
        }
        mb->last = pp;
    }
    free(use);
    free(nuse);
    free(ndef);
    free(fus);
    free(mbs);
    free(cnst.is); /* the constant table was never freed */
    free(cnst.val);
    return mf;
}
