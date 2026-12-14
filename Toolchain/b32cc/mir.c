/* mir.c: the machine IR. The opcode table, the
 * building, the printer, the dump, the verifier. */
#include "mir.h"

static MInst *ml_pool; /* fixed-size pool; mfunc_free returns the structs here */
#include <stdlib.h>
#include <string.h>

/* --no-verify (b32cc's option handling): the verifier runs not */
int mir_no_verify = 1; /* the MIR verifier is a debug check (--verify turns it on) */

/* bit N of an implicit register mask is rN */
#define RB(n) (1 << (n))

const MOpInfo mops[] = {
    [M_LABEL] = {"label",    {MR_LABEL}, 1, 0, 0, 0},
    [M_ADD] = {"add",       {MR_READ, MR_SRC, MR_WRITE}, 3, 0, 0, 0},
    [M_SUB] = {"sub",       {MR_READ, MR_SRC, MR_WRITE}, 3, 0, 0, 0},
    [M_MULTS] = {"mults",   {MR_READ, MR_SRC, MR_WRITE}, 3, 0, 0, 0},
    [M_MULTUHI] = {"multuhi", {MR_READ, MR_SRC, MR_WRITE}, 3, 0, 0, 0},
    [M_DIVS] = {"divs",     {MR_READ, MR_SRC, MR_WRITE}, 3, 0, 0, 0},
    [M_DIVU] = {"divu",     {MR_READ, MR_SRC, MR_WRITE}, 3, 0, 0, 0},
    [M_MODS] = {"mods",     {MR_READ, MR_SRC, MR_WRITE}, 3, 0, 0, 0},
    [M_MODU] = {"modu",     {MR_READ, MR_SRC, MR_WRITE}, 3, 0, 0, 0},
    [M_AND] = {"and",       {MR_READ, MR_SRC, MR_WRITE}, 3, 0, 0, 0},
    [M_OR] = {"or",         {MR_READ, MR_SRC, MR_WRITE}, 3, 0, 0, 0},
    [M_XOR] = {"xor",       {MR_READ, MR_SRC, MR_WRITE}, 3, 0, 0, 0},
    [M_NOT] = {"not",       {MR_READ, MR_WRITE}, 2, 0, 0, 0},
    [M_SHIFTL] = {"shiftl",  {MR_READ, MR_SRC, MR_WRITE}, 3, 0, 0, 0},
    [M_SHIFTR] = {"shiftr",  {MR_READ, MR_SRC, MR_WRITE}, 3, 0, 0, 0},
    [M_SHIFTRS] = {"shiftrs", {MR_READ, MR_SRC, MR_WRITE}, 3, 0, 0, 0},
    [M_SLT] = {"slt",       {MR_READ, MR_SRC, MR_WRITE}, 3, 0, 0, 0},
    [M_SLTU] = {"sltu",     {MR_READ, MR_SRC, MR_WRITE}, 3, 0, 0, 0},
    [M_READ] = {"read",     {MR_OFF, MR_READ, MR_WRITE}, 3, 0, 0, 0},
    [M_READB] = {"readb",   {MR_OFF, MR_READ, MR_WRITE}, 3, 0, 0, 0},
    [M_READBU] = {"readbu", {MR_OFF, MR_READ, MR_WRITE}, 3, 0, 0, 0},
    [M_READH] = {"readh",   {MR_OFF, MR_READ, MR_WRITE}, 3, 0, 0, 0},
    [M_READHU] = {"readhu", {MR_OFF, MR_READ, MR_WRITE}, 3, 0, 0, 0},
    [M_WRITE] = {"write",   {MR_OFF, MR_READ, MR_READ}, 3, 0, 0, 0},
    [M_WRITEB] = {"writeb", {MR_OFF, MR_READ, MR_READ}, 3, 0, 0, 0},
    [M_WRITEH] = {"writeh", {MR_OFF, MR_READ, MR_READ}, 3, 0, 0, 0},
    [M_LOAD32] = {"load32",  {MR_IMM, MR_WRITE}, 2, 0, 0, 0},
    [M_ADDR2REG] = {"addr2reg", {MR_LABEL, MR_WRITE}, 2, 0, 0, 0},
    [M_SAVPC] = {"savpc",    {MR_IMM, MR_WRITE}, 2, 0, 0, 0},
    [M_JUMP] = {"jump",      {MR_TARGET}, 1, 0, 0, 0},
    [M_JUMPR] = {"jumpr",    {MR_IMM, MR_READ}, 2, 0, 0, 0},
    [M_BEQ] = {"beq",        {MR_READ, MR_READ, MR_TARGET}, 3, 0, 0, 0},
    [M_BNE] = {"bne",        {MR_READ, MR_READ, MR_TARGET}, 3, 0, 0, 0},

    [M_ADDR] = {"m_addr",    {MR_WRITE, MR_FRAME}, 2, 1, 0, 0},
    [M_COPY] = {"m_copy",    {MR_COPY, MR_COPY}, 2, 1, 0, 0},
    [M_EQ] = {"m_eq",      {MR_WRITE, MR_READ, MR_SRC}, 3, 1, 0, 0},
    [M_NE] = {"m_ne",      {MR_WRITE, MR_READ, MR_SRC}, 3, 1, 0, 0},
    [M_LES] = {"m_les",    {MR_WRITE, MR_READ, MR_READ}, 3, 1, 0, 0},
    [M_LEU] = {"m_leu",    {MR_WRITE, MR_READ, MR_READ}, 3, 1, 0, 0},
    [M_SEXT] = {"m_sext",  {MR_WRITE, MR_READ, MR_IMM}, 3, 1, 0, 0},
    [M_ZEXT] = {"m_zext",  {MR_WRITE, MR_READ, MR_IMM}, 3, 1, 0, 0},
    [M_MEMCPY] = {"m_memcpy", {MR_IMM, MR_IMM}, 2, 1,
        RB(1) | RB(2), RB(1) | RB(2) | RB(3) | RB(12)},
    [M_ZERO] = {"m_zero",   {MR_IMM, MR_IMM}, 2, 1,
        RB(1), RB(1) | RB(12)},
    [M_CALL] = {"m_call",   {MR_LABEL}, 1, 1,
        RB(4) | RB(5) | RB(6) | RB(7),
        RB(1) | RB(2) | RB(3) | RB(4) | RB(5) | RB(6) | RB(7) | RB(12) | RB(15)},
    [M_CALLI] = {"m_calli", {0, 0, 0}, 0, 1,
        RB(1) | RB(4) | RB(5) | RB(6) | RB(7),
        RB(1) | RB(2) | RB(3) | RB(4) | RB(5) | RB(6) | RB(7) | RB(12) | RB(15)},
    [M_RET] = {"m_ret",     {0, 0, 0}, 0, 1, RB(1) | RB(2), 0},
    [M_HALT] = {"halt",      {MR_READ}, 0, 0, 0, 0},
    /* the real branches, like M_BEQ, and the pseudos, four operands */
    [M_BLT] = {"blt",        {MR_READ, MR_READ, MR_TARGET}, 3, 0, 0, 0},
    [M_BLE] = {"ble",        {MR_READ, MR_READ, MR_TARGET}, 3, 0, 0, 0},
    [M_BGT] = {"bgt",        {MR_READ, MR_READ, MR_TARGET}, 3, 0, 0, 0},
    [M_BGE] = {"bge",        {MR_READ, MR_READ, MR_TARGET}, 3, 0, 0, 0},
    [M_BLTS] = {"blts",      {MR_READ, MR_READ, MR_TARGET}, 3, 0, 0, 0},
    [M_BLES] = {"bles",      {MR_READ, MR_READ, MR_TARGET}, 3, 0, 0, 0},
    [M_BGTS] = {"bgts",      {MR_READ, MR_READ, MR_TARGET}, 3, 0, 0, 0},
    [M_BGES] = {"bges",      {MR_READ, MR_READ, MR_TARGET}, 3, 0, 0, 0},
    [M_BREQ] = {"m_breq",    {MR_READ, MR_READ, MR_TARGET, MR_TARGET}, 4, 1, 0, 0},
    [M_BRNE] = {"m_brne",    {MR_READ, MR_READ, MR_TARGET, MR_TARGET}, 4, 1, 0, 0},
    [M_BRLTS] = {"m_brlts",  {MR_READ, MR_READ, MR_TARGET, MR_TARGET}, 4, 1, 0, 0},
    [M_BRLES] = {"m_brles",  {MR_READ, MR_READ, MR_TARGET, MR_TARGET}, 4, 1, 0, 0},
    [M_BRLTU] = {"m_brltu",  {MR_READ, MR_READ, MR_TARGET, MR_TARGET}, 4, 1, 0, 0},
    [M_BRLEU] = {"m_brleu",  {MR_READ, MR_READ, MR_TARGET, MR_TARGET}, 4, 1, 0, 0},
    [M_BR] = {"m_br",       {MR_READ, MR_TARGET, MR_TARGET}, 3, 1, 0, 0},
    [M_ARG] = {"m_arg",      {MR_COPY, MR_IMM}, 2, 1, 0, 0},
    [M_ARGADDR] = {"m_argaddr", {MR_COPY, MR_IMM}, 2, 1, 0, 0},
};

/* -- the operands' constructors -- */

MOperand mop_preg(int n)
{
    MOperand o = {MO_PREG, n, 0, 0, 0};
    return o;
}

MOperand mop_vreg(int n)
{
    MOperand o = {MO_VREG, n, 0, 0, 0};
    return o;
}

MOperand mop_imm(int v)
{
    MOperand o = {MO_IMM, v, 0, 0, 0};
    return o;
}

MOperand mop_sym(const char *s)
{
    MOperand o = {MO_SYM, 0, 0, s, 0};
    return o;
}

/* intern a symbol string into the function and take ownership of s: the
 * operand copies (*n = *i) share the pointer, so the function owns it once. */
const char *msym(MFunc *f, char *s)
{
    for (struct MSym *m = f->syms; m; m = m->next)
        if (!strcmp(m->s, s)) {
            free(s);
            return m->s;
        }
    struct MSym *m = xcalloc(1, sizeof *m);
    m->s = s;
    m->next = f->syms;
    f->syms = m;
    return s;
}

MOperand mop_frame(int obj, int off)
{
    MOperand o = {MO_FRAME, obj, off, 0, 0};
    return o;
}

MOperand mop_block(MBlock *b)
{
    MOperand o = {MO_BLOCK, 0, 0, 0, b};
    return o;
}

/* -- the building -- */

MFunc *mfunc_new(const char *name)
{
    MFunc *f = xcalloc(1, sizeof *f);
    f->name = name;
    f->last = &f->first;
    return f;
}

/* The memory rule: an MO_SYM operand's string is shared by every copy of the
 * operand and never freed (b32cc is a short-lived process); mfunc_free frees the
 * blocks and the instructions of the final lists only. */
void mfunc_free(MFunc *f)
{
    for (MBlock *b = f->first; b;) {
        MBlock *bn = b->next;
        for (MInst *i = b->first; i;) {
            MInst *in = i->next;
            i->next = ml_pool; /* the operand str's are shared; only the struct returns */
            ml_pool = i;
            i = in;
        }
        free(b->label);
        free(b);
        b = bn;
    }
    for (struct MSym *m = f->syms; m;) {
        struct MSym *n = m->next;
        free(m->s);
        free(m);
        m = n;
    }
    free(f->frame->objs);
    free(f->frame);
    free(f);
}

MBlock *mfunc_block(MFunc *f, const char *label)
{
    MBlock *b = xcalloc(1, sizeof *b);
    b->label = format("%s", label);
    b->last = &b->first;
    *f->last = b;
    f->last = &b->next;
    return b;
}

static MInst *mlist_inst(MList *l, MOp op, int n_op, MOperand o1, MOperand o2, MOperand o3, MOperand o4)
{
    MInst *i = ml_pool;
    if (i) {
        ml_pool = i->next;
        memset(i, 0, sizeof *i);
    } else
        i = xcalloc(1, sizeof *i);
    i->op = op;
    i->n_op = n_op;
    if (n_op > 0)
        i->o[0] = o1;
    if (n_op > 1)
        i->o[1] = o2;
    if (n_op > 2)
        i->o[2] = o3;
    if (n_op > 3) /* the fourth operand */
        i->o[3] = o4;
    mlist_append(l, i);
    return i;
}

void mlist_init(MList *l)
{
    l->first = NULL;
    l->last = &l->first;
}

void mlist_append(MList *l, MInst *i)
{
    if (!l->first)
        l->first = i;
    else
        *l->last = i;
    i->next = NULL;
    l->last = &i->next;
}

MInst *mlist_inst0(MList *l, MOp op) { return mlist_inst(l, op, 0, mop_imm(0), mop_imm(0), mop_imm(0), mop_imm(0)); }
MInst *mlist_inst1(MList *l, MOp op, MOperand o1) { return mlist_inst(l, op, 1, o1, mop_imm(0), mop_imm(0), mop_imm(0)); }
MInst *mlist_inst2(MList *l, MOp op, MOperand o1, MOperand o2) { return mlist_inst(l, op, 2, o1, o2, mop_imm(0), mop_imm(0)); }
MInst *mlist_inst3(MList *l, MOp op, MOperand o1, MOperand o2, MOperand o3) { return mlist_inst(l, op, 3, o1, o2, o3, mop_imm(0)); }

/* the fresh list's instructions go into the block's place; the old list's instruction
 * structs are freed here -- every pass copies instructions into the fresh list
 * (*n = *i or list_copy), and the operand strings stay shared and unfreed as usual */
void mlist_swap(MBlock *b, MList *l)
{
    for (MInst *i = b->first; i;) { /* the abandoned list */
        MInst *in = i->next;
        free(i);
        i = in;
    }
    b->first = l->first;
    b->last = l->last;
    mlist_init(l); /* the pass reuses the list for the next block */
}

static MInst *mfunc_inst(MBlock *b, MOp op, int n_op, MOperand o1, MOperand o2, MOperand o3, MOperand o4)
{
    MList l = {b->first, b->last};
    MInst *i = mlist_inst(&l, op, n_op, o1, o2, o3, o4);
    b->first = l.first; /* the append went into b's own list, keep its ends */
    b->last = l.last;
    return i;
}

MInst *mfunc_inst0(MBlock *b, MOp op)
{
    return mfunc_inst(b, op, 0, mop_imm(0), mop_imm(0), mop_imm(0), mop_imm(0));
}

MInst *mfunc_inst1(MBlock *b, MOp op, MOperand o1)
{
    return mfunc_inst(b, op, 1, o1, mop_imm(0), mop_imm(0), mop_imm(0));
}

MInst *mfunc_inst2(MBlock *b, MOp op, MOperand o1, MOperand o2)
{
    return mfunc_inst(b, op, 2, o1, o2, mop_imm(0), mop_imm(0));
}

MInst *mfunc_inst3(MBlock *b, MOp op, MOperand o1, MOperand o2, MOperand o3)
{
    return mfunc_inst(b, op, 3, o1, o2, o3, mop_imm(0));
}

/* the fourth operand, for the pseudos m_brXX */
MInst *mfunc_inst4(MBlock *b, MOp op, MOperand o1, MOperand o2, MOperand o3, MOperand o4)
{
    return mfunc_inst(b, op, 4, o1, o2, o3, o4);
}

/* -- the printer -- */

static void print_operand(const MOperand *o, FILE *out)
{
    switch (o->kind) {
    case MO_PREG:
        fprintf(out, "r%d", o->v);
        break;
    case MO_VREG: /* the dump's form */
        fprintf(out, "v%d", o->v);
        break;
    case MO_IMM:
        fprintf(out, "%d", o->v);
        break;
    case MO_SYM:
        fputs(o->str, out);
        break;
    case MO_BLOCK:
        fputs(o->blk->label, out);
        break;
    case MO_FRAME: /* the dump's form */
        fprintf(out, "[f%d+%d]", o->v, o->off);
        break;
    }
}

void mir_print(const MFunc *f, FILE *out)
{
    for (const MBlock *b = f->first; b; b = b->next) {
        fprintf(out, "%s:\n", b->label);
        for (const MInst *i = b->first; i; i = i->next) {
            if (i->op == M_LABEL) /* a local label, its line like a block's */
                fprintf(out, "%s:\n", i->o[0].str);
            else {
                fprintf(out, "    %s", mops[i->op].mnemonic);
                for (int k = 0; k < i->n_op; k++) {
                    fputc(' ', out);
                    print_operand(&i->o[k], out);
                }
                fputc('\n', out);
            }
        }
    }
}

/* -- the dump -- */

void mir_dump(IrProgram *prog, const char *after, FILE *out)
{
    for (const IrFunc *f = prog->funcs; f; f = f->next) {
        MFunc *mf = isel_func(f);
        mir_verify(mf, "isel");
        if (!after || strcmp(after, "isel")) { /* isel stays the dump before the rewrite */
            ra_graph(mf);
            mir_verify(mf, "ralloc");
            if (!after || strcmp(after, "ralloc")) {
                if (mir_sched) { /* the scheduler after ralloc */
                    sched_func(mf);
                    mir_verify(mf, "sched");
                }
                if (!after || strcmp(after, "sched")) {
                    frame_func(mf);
                    mir_verify(mf, "frame");
                    if (!after || strcmp(after, "expand")) {
                        expand_func(mf);
                        mir_verify(mf, "expand");
                    }
                }
            }
        }
        mir_print(mf, out);
        mfunc_free(mf);
    }
}

/* -- the verifier -- */

static const char *role_name(MRole r)
{
    static const char *n[] = {"a register read", "a register written", "a register or an immediate",
                              "an immediate", "a label", "a block", "a label or a block",
                              "an offset (an immediate or a frame object)", "a frame object",
                              "a register or a frame object"};
    return n[r];
}

static const char *kind_name(MOKind k)
{
    static const char *n[] = {"MO_PREG", "MO_VREG", "MO_IMM", "MO_SYM", "MO_BLOCK", "MO_FRAME"};
    return n[k];
}

/* does the operand's kind fit the table's role */
static int fits(MRole role, MOKind kind)
{
    switch (role) {
    case MR_READ:
    case MR_WRITE:
        return kind == MO_PREG || kind == MO_VREG;
    case MR_SRC:
        return kind == MO_PREG || kind == MO_VREG || kind == MO_IMM;
    case MR_IMM:
        return kind == MO_IMM;
    case MR_LABEL:
        return kind == MO_SYM;
    case MR_BLOCK:
        return kind == MO_BLOCK;
    case MR_TARGET:
        return kind == MO_SYM || kind == MO_BLOCK || kind == MO_IMM; /* the byte offset */
    case MR_OFF:
        return kind == MO_IMM || kind == MO_FRAME;
    case MR_FRAME:
        return kind == MO_FRAME;
    case MR_COPY:
        return kind == MO_PREG || kind == MO_VREG || kind == MO_IMM || kind == MO_FRAME;
    }
    return 0;
}

static void verify_err(const MFunc *f, const MBlock *b, int n, const char *pass, const char *what, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, what);
    vsnprintf(buf, sizeof buf, what, ap);
    va_end(ap);
    fatal("internal error: MIR verify after %s: function %s, block %s, instruction %d: %s",
          pass, f->name, b->label, n, buf);
}

void mir_verify(const MFunc *f, const char *pass)
{
    if (mir_no_verify)
        return;
    /* the checks per pass: after ralloc no virtual register is left, after frame
     * no frame object, after expand no pseudo */
    int stage = !strcmp(pass, "isel") ? 0
                : !strcmp(pass, "ralloc") || !strcmp(pass, "sched") ? 1
                : !strcmp(pass, "frame") ? 2 : 3;
    for (const MBlock *b = f->first; b; b = b->next) {
        int n = 0;
        for (const MInst *i = b->first; i; i = i->next, n++) {
            const MOpInfo *info = &mops[i->op];
            if (i->n_op != info->n_op)
                verify_err(f, b, n, pass, "%d operands, the table says %d", i->n_op, info->n_op);
            if (stage >= 3 && info->is_pseudo)
                verify_err(f, b, n, pass, "a pseudo remains after expand");
            for (int k = 0; k < i->n_op; k++) {
                const MOperand *o = &i->o[k];
                if (!fits(info->role[k], o->kind))
                    verify_err(f, b, n, pass, "operand %d, kind %s, does not fit the role %s",
                               k, kind_name(o->kind), role_name(info->role[k]));
                if (o->kind == MO_BLOCK) {
                    int named = 0;
                    for (const MBlock *b2 = f->first; b2; b2 = b2->next)
                        if (b2 == o->blk) {
                            named = 1;
                            break;
                        }
                    if (!named)
                        verify_err(f, b, n, pass, "block operand %d is not a block of this function", k);
                }
                if (stage >= 1 && o->kind == MO_VREG)
                    verify_err(f, b, n, pass, "operand %d, a virtual register, remains after ralloc", k);
                if (stage >= 2 && o->kind == MO_FRAME)
                    verify_err(f, b, n, pass, "operand %d, a frame object, remains after frame", k);
                if (o->kind == MO_FRAME && (!f->frame || o->v < 0 || o->v >= f->frame->nobjs))
                    verify_err(f, b, n, pass, "operand %d names a frame object that is not in the function", k);
            }
        }
    }
}
