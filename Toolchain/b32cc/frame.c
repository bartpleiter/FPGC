/* frame.c: the third (frame) and fourth (expand) back-end passes
 *. frame: the
 * frame objects get their offsets in the frame, the prologue and
 * epilogue are made, an offset outside -32768..32767 through r12. expand:
 * each pseudo is the instructions the IR instruction has today. */
#include "b32cc.h"
#include "mir.h"

/* the reads and writes (whose first operand is an offset) */
static int is_mem(MOp op) {
    return op >= M_READ && op <= M_WRITEH;
}

/* the instruction, copied into the fresh list */
static MInst *list_copy(MList *l, MInst *i) {
    MInst *n = xmalloc(sizeof *n);
    *n = *i;
    mlist_append(l, n);
    return n;
}

/* a pseudo with a frame object in an operand */
static int has_frame(const MInst *i) {
    for (int k = 0; k < mops[i->op].n_op; k++)
        if (i->o[k].kind == MO_FRAME)
            return 1;
    return 0;
}

void frame_func(MFunc *f) {
    struct Frame *fr = f->frame;
    /* The homes, in the order of their virtual registers */
    for (int v = 0; v < f->nvregs; v++)
        fr->objs[v].off = -12 - 4 * v;
    /* The slots' offsets: a cursor starts at
     * -8 - 4*nvregs; each slot subtracts its size, the cursor rounded down to its alignment. */
    int cursor = -8 - 4 * f->nvregs;
    for (int k = f->nvregs; k < fr->nobjs; k++) {
        cursor -= fr->objs[k].size;
        cursor &= -fr->objs[k].align;
        fr->objs[k].off = cursor;
    }
    /* The registers the body uses and the callee preserves (r8-r11) are saved
     * in words after the slots, one each, and restored on the return (step 5) */
    int used[4] = {0, 0, 0, 0}, nsav = 0;
    for (MBlock *b = f->first; b; b = b->next)
        for (MInst *i = b->first; i; i = i->next)
            for (int k = 0; k < i->n_op; k++)
                if (i->o[k].kind == MO_PREG && i->o[k].v >= 8 && i->o[k].v <= 11)
                    used[i->o[k].v - 8] = 1;
    for (int r = 0; r < 4; r++)
        nsav += used[r];
    if (nsav) {
        FrameObj *objs = xmalloc((size_t)(fr->nobjs + nsav) * sizeof *objs);
        for (int k = 0; k < fr->nobjs; k++)
            objs[k] = fr->objs[k];
        free(fr->objs); /* the isel-sized array was leaked */
        fr->objs = objs;
    }
    fr->savebase = fr->nobjs;
    for (int r = 0; r < 4; r++) {
        if (!used[r])
            continue;
        fr->saves[fr->nsaves++] = r + 8;
        cursor &= -4;
        cursor -= 4;
        fr->objs[fr->nobjs].off = cursor;
        fr->objs[fr->nobjs].size = fr->objs[fr->nobjs].align = 4;
        fr->nobjs++;
    }
    /* The whole frame: 8 (return address and fp) + the homes + the slots
     * (and the saved registers), rounded up to 4, plus the outgoing argument
     * words at sp. */
    fr->size = (8 + 4 * f->nvregs + (-8 - 4 * f->nvregs - cursor) + 4 * f->maxargs + 3) & ~3;

    MList l;
    mlist_init(&l);
    for (MBlock *b = f->first; b; b = b->next) {
        if (b == f->first) { /* the entry: the prologue */
            mlist_inst3(&l, M_OR, mop_preg(13), mop_preg(0), mop_preg(12));
            if (fr->size <= 32767)
                mlist_inst3(&l, M_SUB, mop_preg(13), mop_imm(fr->size), mop_preg(13));
            else {
                mlist_inst2(&l, M_LOAD32, mop_imm(fr->size), mop_preg(1));
                mlist_inst3(&l, M_SUB, mop_preg(13), mop_preg(1), mop_preg(13));
            }
            mlist_inst3(&l, M_WRITE, mop_imm(-4), mop_preg(12), mop_preg(15));
            mlist_inst3(&l, M_WRITE, mop_imm(-8), mop_preg(12), mop_preg(14));
            mlist_inst3(&l, M_OR, mop_preg(12), mop_preg(0), mop_preg(14));
            /* the saved registers, the frame pointer now set (r14) */
            for (int s = 0; s < fr->nsaves; s++) {
                int off = fr->objs[fr->savebase + s].off, r = fr->saves[s];
                if (off >= -32768 && off <= 32767)
                    mlist_inst3(&l, M_WRITE, mop_imm(off), mop_preg(14), mop_preg(r));
                else {
                    mlist_inst2(&l, M_LOAD32, mop_imm(off), mop_preg(12));
                    mlist_inst3(&l, M_ADD, mop_preg(14), mop_preg(12), mop_preg(12));
                    mlist_inst3(&l, M_WRITE, mop_imm(0), mop_preg(12), mop_preg(r));
                }
            }
        }
        for (MInst *i = b->first; i; i = i->next) {
            if (i->op == M_ADDR) { /* the address of the frame object's bytes, in rd */
                int off = fr->objs[i->o[1].v].off;
                MOperand rd = i->o[0];
                if (off >= -32768 && off <= 32767)
                    mlist_inst3(&l, M_ADD, mop_preg(14), mop_imm(off), rd);
                else {
                    mlist_inst2(&l, M_LOAD32, mop_imm(off), rd);
                    mlist_inst3(&l, M_ADD, mop_preg(14), rd, rd);
                }
                continue;
            }
            if (is_mem(i->op) && i->o[0].kind == MO_FRAME) { /* [fK+off] is off plus the object's offset */
                int off = fr->objs[i->o[0].v].off + i->o[0].off;
                MInst *n;
                if (off >= -32768 && off <= 32767)
                    n = list_copy(&l, i), n->o[0] = mop_imm(off);
                else {
                    mlist_inst2(&l, M_LOAD32, mop_imm(off), mop_preg(12));
                    mlist_inst3(&l, M_ADD, mop_preg(14), mop_preg(12), mop_preg(12));
                    n = list_copy(&l, i), n->o[0] = mop_imm(0), n->o[1] = mop_preg(12);
                }
                continue;
            }
            if (has_frame(i)) { /* a pseudo: each frame object becomes its offset from fp */
                MInst *n = xmalloc(sizeof *n);
                *n = *i;
                for (int k = 0; k < mops[i->op].n_op; k++) {
                    if (i->o[k].kind != MO_FRAME)
                        continue;
                    int off = fr->objs[i->o[k].v].off + i->o[k].off;
                    if (off >= -32768 && off <= 32767)
                        n->o[k] = mop_imm(off);
                    else { /* outside the range, as today: the address goes through r12, which the
                             * pseudo's access then takes for its base (expand) */
                        mlist_inst2(&l, M_LOAD32, mop_imm(off), mop_preg(12));
                        mlist_inst3(&l, M_ADD, mop_preg(14), mop_preg(12), mop_preg(12));
                        n->o[k] = mop_preg(12);
                    }
                }
                mlist_append(&l, n);
                continue;
            }
            /* a copy, not the instruction itself: appending it would cut the old list */
            list_copy(&l, i);
        }
        mlist_swap(b, &l);
    }
}

/* one label per memcpy or zero loop, counting over the whole program, as the numbering does today */
static int elab;

/* a far frame object past the range: the frame pass left it as preg r12, its address, to base on */
static int d_is_far(MOperand o)
{
    return o.kind == MO_PREG && o.v == 12;
}

/* branches that fall through.
 * A branch reaches ±32 KiB, 8191 words; 8000 leaves a margin. */
#define NEAR_WORDS 8000

/* the words an instruction occupies: upper bounds, the lowering only shrinks code */
static int words_of(const MInst *i)
{
    switch (i->op) {
    case M_LABEL: return 0;
    case M_LOAD32: case M_ADDR2REG: return 2;
    case M_BR: /* the three instructions it lowers to at most */
    case M_BREQ: case M_BRNE: case M_BRLTS: /* as m_br */
    case M_BRLES: case M_BRLTU: case M_BRLEU:
        return 3;
    }
    return 1;
}

/* a branch's two conditions: the opcode taken when the condition holds
 * (yes) and the one taken when it does not (no), and the two registers they
 * compare. m_br compares its operand against r0; an m_brXX compares two
 * registers */
typedef struct {
    int yes, no;
    int toff; /* the operand where the two targets are: 1 for m_br, 2 for an m_brXX */
    MOperand a, b;
} BrCond;

static int cond_of(const MInst *i, BrCond *c)
{
    switch (i->op) {
    case M_BR:
        c->yes = M_BNE; c->no = M_BEQ; c->toff = 1; c->a = i->o[0]; c->b = mop_preg(0); return 1;
    case M_BREQ:
        c->yes = M_BEQ; c->no = M_BNE; break;
    case M_BRNE:
        c->yes = M_BNE; c->no = M_BEQ; break;
    case M_BRLTS:
        c->yes = M_BLTS; c->no = M_BGES; break;
    case M_BRLES:
        c->yes = M_BLES; c->no = M_BGTS; break;
    case M_BRLTU:
        c->yes = M_BLT; c->no = M_BGE; break;
    case M_BRLEU:
        c->yes = M_BLE; c->no = M_BGT; break;
    default:
        return 0;
    }
    c->toff = 2; c->a = i->o[0]; c->b = i->o[1];
    return 1;
}

static int near_to(int x, int y)
{
    int d = x - y;
    return (d < 0 ? -d : d) < NEAR_WORDS;
}

/* the first walk gives each block its address in words, the sum of words_of
 * before it; the second lowers each m_br c T F into a beq or bne to a nearby
 * target or fall-through block, a jump only when the target is beyond reach.
 * each m_brXX as well, with the yes/no opcodes of its table row */
static void lower_branches(MFunc *f)
{
    int a = 0;
    for (MBlock *b = f->first; b; b = b->next) {
        b->addr = a;
        for (MInst *i = b->first; i; i = i->next)
            a += words_of(i);
    }
    MList l;
    mlist_init(&l);
    for (MBlock *b = f->first; b; b = b->next) {
        a = b->addr;
        for (MInst *i = b->first; i;) {
            MInst *nx = i->next;
            BrCond c;
            if (!cond_of(i, &c)) {
                list_copy(&l, i);
                a += words_of(i);
                i = nx;
                continue;
            }
            MOperand T = i->o[c.toff], F = i->o[c.toff + 1];
            MBlock *N = nx ? NULL : b->next; /* the block it falls into, if any */
            int tnear = near_to(T.blk->addr, a), fnear = near_to(F.blk->addr, a);
            if (T.blk == F.blk) { /* both ways to one block */
                if (T.blk != N)
                    mlist_inst1(&l, M_JUMP, T);
            } else if (F.blk == N) {
                if (tnear)
                    mlist_inst3(&l, c.yes, c.a, c.b, T);
                else {
                    mlist_inst3(&l, c.no, c.a, c.b, mop_imm(8));
                    mlist_inst1(&l, M_JUMP, T);
                }
            } else if (T.blk == N) {
                if (fnear)
                    mlist_inst3(&l, c.no, c.a, c.b, F);
                else {
                    mlist_inst3(&l, c.yes, c.a, c.b, mop_imm(8));
                    mlist_inst1(&l, M_JUMP, F);
                }
            } else if (tnear) {
                mlist_inst3(&l, c.yes, c.a, c.b, T);
                mlist_inst1(&l, M_JUMP, F);
            } else {
                mlist_inst3(&l, c.no, c.a, c.b, mop_imm(8));
                mlist_inst1(&l, M_JUMP, T);
                mlist_inst1(&l, M_JUMP, F);
            }
            i = nx;
        }
        mlist_swap(b, &l);
    }
}

void expand_func(MFunc *f) {
    struct Frame *fr = f->frame;
    MList l;
    mlist_init(&l);
    for (MBlock *b = f->first; b; b = b->next) {
        for (MInst *i = b->first; i; i = i->next) {
            if (i->op == M_EQ || i->op == M_NE || i->op == M_LES || i->op == M_LEU) {
                /* today's two instructions, the destination as the temporary */
                MOperand d = i->o[0], a = i->o[1], c = i->o[2];
                MOp ins = i->op == M_LES ? M_SLT : M_SLTU;
                if (i->op == M_EQ || i->op == M_NE)
                    mlist_inst3(&l, M_XOR, a, c, d);
                else
                    mlist_inst3(&l, ins, c, a, d);
                if (i->op == M_EQ)
                    mlist_inst3(&l, M_SLTU, d, mop_imm(1), d);
                else if (i->op == M_NE)
                    mlist_inst3(&l, M_SLTU, mop_preg(0), d, d);
                else
                    mlist_inst3(&l, M_XOR, d, mop_imm(1), d);
                continue;
            }
            if (i->op == M_SEXT || i->op == M_ZEXT) {
                MOperand d = i->o[0], a = i->o[1];
                int sh = i->o[2].v;
                if (i->op == M_SEXT) {
                    mlist_inst3(&l, M_SHIFTL, a, mop_imm(sh), d);
                    mlist_inst3(&l, M_SHIFTRS, d, mop_imm(sh), d);
                } else if (sh == 0) /* one byte: and 255 */
                    mlist_inst3(&l, M_AND, a, mop_imm(255), d);
                else {
                    mlist_inst3(&l, M_SHIFTL, a, mop_imm(sh), d);
                    mlist_inst3(&l, M_SHIFTR, d, mop_imm(sh), d);
                }
                continue;
            }
            if (i->op == M_MEMCPY || i->op == M_ZERO) {
                /* today's unrolled or looping copy, dst in r1, src in r2, the count in r12 */
                int n = i->o[0].v, u = i->o[1].v, cp = i->op == M_MEMCPY;
                MOp rm = u == 1 ? M_READBU : u == 2 ? M_READHU : M_READ;
                MOp wm = u == 1 ? M_WRITEB : u == 2 ? M_WRITEH : M_WRITE;
                MOperand w = cp ? mop_preg(3) : mop_preg(0); /* the copy's source, 0 for zero */
                if (n <= 16) {
                    for (int j = 0; j < n; j++) {
                        if (cp)
                            mlist_inst3(&l, rm, mop_imm(j * u), mop_preg(2), mop_preg(3));
                        mlist_inst3(&l, wm, mop_imm(j * u), mop_preg(1), w);
                    }
                } else {
                    MOperand lab = mop_sym(msym(f, format("M%d", elab++)));
                    mlist_inst2(&l, M_LOAD32, mop_imm(n), mop_preg(12));
                    mlist_inst1(&l, M_LABEL, lab);
                    if (cp)
                        mlist_inst3(&l, rm, mop_imm(0), mop_preg(2), mop_preg(3));
                    mlist_inst3(&l, wm, mop_imm(0), mop_preg(1), w);
                    mlist_inst3(&l, M_ADD, mop_preg(1), mop_imm(u), mop_preg(1));
                    if (cp)
                        mlist_inst3(&l, M_ADD, mop_preg(2), mop_imm(u), mop_preg(2));
                    mlist_inst3(&l, M_SUB, mop_preg(12), mop_imm(1), mop_preg(12));
                    mlist_inst3(&l, M_BNE, mop_preg(12), mop_preg(0), lab);
                }
                continue;
            }
            if (i->op == M_COPY) {
                /* a far home is preg r12: the frame pass put its address there, the access is at 0 r12 */
                MOperand d = i->o[0], s = i->o[1];
                int df = d_is_far(d), sf = d_is_far(s);
                MOperand db = df ? mop_preg(12) : mop_preg(14), sb = sf ? mop_preg(12) : mop_preg(14);
                if (!df && !sf && d.kind == MO_PREG && s.kind == MO_PREG) {
                    if (d.v != s.v) /* a register copied to itself disappears */
                        mlist_inst3(&l, M_OR, s, mop_preg(0), d);
                } else if (!df && d.kind == MO_PREG) {
                    /* a home to a register: one read straight into the register */
                    mlist_inst3(&l, M_READ, sf ? mop_imm(0) : s, sb, d);
                } else if (!sf && s.kind == MO_PREG)
                    mlist_inst3(&l, M_WRITE, df ? mop_imm(0) : d, db, s);
                else { /* two homes: a read into r3, a write from it */
                    mlist_inst3(&l, M_READ, sf ? mop_imm(0) : s, sb, mop_preg(3));
                    mlist_inst3(&l, M_WRITE, df ? mop_imm(0) : d, db, mop_preg(3));
                }
                continue;
            }
            if (i->op == M_CALL || i->op == M_CALLI) {
                mlist_inst2(&l, M_SAVPC, mop_imm(8), mop_preg(15));
                if (i->op == M_CALL)
                    mlist_inst1(&l, M_JUMP, i->o[0]);
                else
                    mlist_inst2(&l, M_JUMPR, mop_imm(0), mop_preg(1));
                continue;
            }
            if (i->op == M_RET) {
                /* the saved registers, while the frame pointer is still set */
                for (int s = 0; s < fr->nsaves; s++) {
                    int off = fr->objs[fr->savebase + s].off, r = fr->saves[s];
                    if (off >= -32768 && off <= 32767)
                        mlist_inst3(&l, M_READ, mop_imm(off), mop_preg(14), mop_preg(r));
                    else {
                        mlist_inst2(&l, M_LOAD32, mop_imm(off), mop_preg(12));
                        mlist_inst3(&l, M_ADD, mop_preg(14), mop_preg(12), mop_preg(12));
                        mlist_inst3(&l, M_READ, mop_imm(0), mop_preg(12), mop_preg(r));
                    }
                }
                /* r13 is restored by or'ing r14 in (it holds the caller's r13) */
                mlist_inst3(&l, M_OR, mop_preg(14), mop_preg(0), mop_preg(13));
                mlist_inst3(&l, M_READ, mop_imm(-4), mop_preg(13), mop_preg(15));
                mlist_inst3(&l, M_READ, mop_imm(-8), mop_preg(13), mop_preg(14));
                mlist_inst2(&l, M_JUMPR, mop_imm(0), mop_preg(15));
                continue;
            }
            if (i->op == M_ARG) {
                /* the i-th argument word, at fp + 4*i if variadic, else fp + 4*(i-4), via r1 */
                int a = i->o[1].v, df = d_is_far(i->o[0]);
                mlist_inst3(&l, M_READ, mop_imm(f->is_variadic ? 4 * a : 4 * (a - 4)), mop_preg(14),
                            mop_preg(1));
                mlist_inst3(&l, M_WRITE, df ? mop_imm(0) : i->o[0], df ? mop_preg(12) : mop_preg(14),
                            mop_preg(1));
                continue;
            }
            if (i->op == M_ARGADDR) {
                int off = 4 * i->o[1].v, df = d_is_far(i->o[0]);
                if (off >= -32768 && off <= 32767)
                    mlist_inst3(&l, M_ADD, mop_preg(14), mop_imm(off), mop_preg(3));
                else {
                    mlist_inst2(&l, M_LOAD32, mop_imm(off), mop_preg(3));
                    mlist_inst3(&l, M_ADD, mop_preg(14), mop_preg(3), mop_preg(3));
                }
                mlist_inst3(&l, M_WRITE, df ? mop_imm(0) : i->o[0], df ? mop_preg(12) : mop_preg(14),
                            mop_preg(3));
                continue;
            }
            list_copy(&l, i);
        }
        mlist_swap(b, &l);
    }
    lower_branches(f);
}
