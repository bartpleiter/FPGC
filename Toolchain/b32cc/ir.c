/* ir.c: building and printing the IR of b32cc. */
#include "b32cc.h"
#include <stdlib.h>

IrFunc *ir_new_func(IrProgram *prog, const char *name) {
    IrFunc *f = xcalloc(1, sizeof *f);
    f->name = name;
    IrFunc **p = &prog->funcs;
    while (*p)
        p = &(*p)->next;
    *p = f;
    return f;
}

/* Block (label) numbers are program-wide: the labels are plain L%d. */
static int next_block_id;

Block *ir_new_block(IrFunc *f) {
    Block *b = xcalloc(1, sizeof *b);
    b->id = next_block_id++;
    if (f->blocks) {
        f->last_block->next = b;
        b->prev = f->last_block;
    } else
        f->blocks = b;
    f->last_block = b;
    return b;
}

int ir_ids_used(void) { return next_block_id; } /* the program's block-id space */

static void wide_grow(IrFunc *f, int v) {
    int cap = f->cwide ? f->cwide + f->cwide / 8 + 16 : 16;
    while (cap <= v) cap *= 2; /* legalize may free: v can jump past the old cap */
    if (f->wide) {
        f->wide = realloc(f->wide, (size_t)cap * sizeof *f->wide);
        if (!f->wide)
            fatal("out of memory");
    } else
        f->wide = xcalloc((size_t)cap, sizeof *f->wide); /* the first: zeroed, not a stale chunk */
    f->cwide = cap;
}

int ir_new_vreg(IrFunc *f) {
    int v = f->nvregs++;
    if (v >= f->cwide) /* not ==: legalize frees the array; a later pass adds vregs */
        wide_grow(f, v);
    f->wide[v] = 0; /* this is a 32-bit register */
    return v;
}

int ir_new_vreg64(IrFunc *f) { /* a 64-bit virtual register */
    int v = f->nvregs++;
    if (v >= f->cwide)
        wide_grow(f, v);
    f->wide[v] = 1;
    return v;
}

int ir_new_slot(IrFunc *f, int size, int align) {
    if (f->nslots == f->cslots) { /* geometric: realloc by one is O(n^2) in a big function */
        int cap = f->cslots ? f->cslots + f->cslots / 8 + 16 : 16;
        IrSlot *g = realloc(f->slots, (size_t)cap * sizeof *g);
        if (!g)
            fatal("out of memory");
        f->slots = g;
        f->cslots = cap;
    }
    f->slots[f->nslots].size = size;
    f->slots[f->nslots].align = align;
    return f->nslots++;
}

IrInst *ir_emit(Block *b, IrOp op) {
    IrInst *i = xcalloc(1, sizeof *i);
    i->op = op;
    i->d = i->a = i->b = i->d2 = -1;
    if (b->first)
        b->last->next = i;
    else
        b->first = i;
    b->last = i;
    return i;
}

int ir_is_terminator(IrOp op) {
    return op == IR_RET || op == IR_JMP || op == IR_BR;
}

static const char *op_name(IrOp op) {
    static const char *n[] = {[IR_CONST] = "const", [IR_COPY] = "copy", [IR_SLOT] = "slot",
                              [IR_GLOBAL] = "global", [IR_ADD] = "add", [IR_SUB] = "sub",
                              [IR_MUL] = "mul", [IR_MULHU] = "mulhu", [IR_DIVS] = "/", [IR_DIVU] = "/u",
                              [IR_MODS] = "%", [IR_MODU] = "%u", [IR_AND] = "&", [IR_OR] = "|",
                              [IR_XOR] = "^", [IR_SHL] = "<<", [IR_SHR] = ">>", [IR_SAR] = ">>s",
                              [IR_EQ] = "==", [IR_NE] = "!=", [IR_LTS] = "<", [IR_LES] = "<=",
                              [IR_LTU] = "<u", [IR_LEU] = "<=u", [IR_NEG] = "-", [IR_NOT] = "~",
                              [IR_SEXT] = "sext", [IR_ZEXT] = "zext", [IR_SEXT64] = "sext64",
                              [IR_ZEXT64] = "zext64", [IR_TRUNC64] = "trunc64",
                              [IR_LOAD] = "load", [IR_STORE] = "store", [IR_MEMCPY] = "memcpy", [IR_ZERO] = "zero",
                              [IR_CALL] = "call", [IR_CALLI] = "calli",
                              [IR_VASTART] = "vastart",
                              [IR_RET] = "ret", [IR_JMP] = "jump", [IR_BR] = "br",
                              [IR_PHI] = "phi", [IR_GETSP] = "getsp", [IR_SETSP] = "setsp"};
    return n[op];
}

/* the registers an instruction writes and reads (the doc's table, the two masks below; op JMP is 0/0). -1 fields are absent; reads[] must hold nargs + 2 slots. A parameter (f->params) counts as written once, at the entry, by no instruction. */
enum { F_D, F_D2, F_A, F_B, F_ARGS };
#define W (1 << F_D)
#define BIN (1 << F_A) | (1 << F_B)
static const int op_writes[] = {
    [IR_CONST] = W, [IR_COPY] = W, [IR_SLOT] = W, [IR_GLOBAL] = W,
    [IR_ADD] = W, [IR_SUB] = W, [IR_MUL] = W, [IR_DIVS] = W, [IR_DIVU] = W, [IR_MODS] = W, [IR_MODU] = W,
    [IR_AND] = W, [IR_OR] = W, [IR_XOR] = W, [IR_SHL] = W, [IR_SHR] = W, [IR_SAR] = W, [IR_MULHU] = W,
    [IR_EQ] = W, [IR_NE] = W, [IR_LTS] = W, [IR_LES] = W, [IR_LTU] = W, [IR_LEU] = W,
    [IR_NEG] = W, [IR_NOT] = W, [IR_SEXT] = W, [IR_ZEXT] = W, [IR_SEXT64] = W, [IR_ZEXT64] = W,
    [IR_TRUNC64] = W, [IR_LOAD] = W, [IR_CALL] = W | (1 << F_D2), [IR_CALLI] = W | (1 << F_D2),
    [IR_VASTART] = W, [IR_PHI] = W, [IR_GETSP] = W,
    [IR_SETSP] = 0, /* IR_SETSP writes nothing: sp is not a vreg; the entry keeps
        the table covering the last opcode (UBSan read past its end) */
};
static const int op_reads[] = {
    [IR_COPY] = 1 << F_A, [IR_NEG] = 1 << F_A, [IR_NOT] = 1 << F_A, [IR_SEXT] = 1 << F_A,
    [IR_ZEXT] = 1 << F_A, [IR_SEXT64] = 1 << F_A, [IR_ZEXT64] = 1 << F_A, [IR_TRUNC64] = 1 << F_A,
    [IR_LOAD] = 1 << F_A, [IR_ZERO] = 1 << F_A, [IR_BR] = 1 << F_A,
    [IR_ADD] = BIN, [IR_SUB] = BIN, [IR_MUL] = BIN, [IR_DIVS] = BIN, [IR_DIVU] = BIN, [IR_MODS] = BIN,
    [IR_MODU] = BIN, [IR_AND] = BIN, [IR_OR] = BIN, [IR_XOR] = BIN, [IR_SHL] = BIN, [IR_SHR] = BIN,
    [IR_SAR] = BIN, [IR_MULHU] = BIN, [IR_EQ] = BIN, [IR_NE] = BIN, [IR_LTS] = BIN, [IR_LES] = BIN,
    [IR_LTU] = BIN, [IR_LEU] = BIN,
    [IR_STORE] = BIN, /* the address, the value */ [IR_MEMCPY] = BIN,
    [IR_CALL] = 1 << F_ARGS, /* the args */ [IR_CALLI] = (1 << F_A) | (1 << F_ARGS), /* the callee's address too */
    [IR_RET] = (1 << F_A) | (1 << F_D2),
    [IR_PHI] = 1 << F_ARGS, /* args[k], at the end of from[k] */
    [IR_SETSP] = 1 << F_A,
};
void ir_inst_regs(IrInst *i, int writes[2], int *nwrites, int *reads, int *nreads) {
    *nwrites = *nreads = 0;
    int w = op_writes[i->op], r = op_reads[i->op];
    if ((w & (1 << F_D)) && i->d >= 0)
        writes[(*nwrites)++] = i->d;
    if ((w & (1 << F_D2)) && i->d2 >= 0)
        writes[(*nwrites)++] = i->d2;
    if ((r & (1 << F_A)) && i->a >= 0)
        reads[(*nreads)++] = i->a;
    if ((r & (1 << F_B)) && i->b >= 0)
        reads[(*nreads)++] = i->b;
    if ((r & (1 << F_D2)) && i->d2 >= 0)
        reads[(*nreads)++] = i->d2;
    if (r & (1 << F_ARGS))
        for (int k = 0; k < i->nargs; k++)
            if (i->args[k] >= 0)
                reads[(*nreads)++] = i->args[k];
}

/* the register's name: w%d for a 64-bit one, v%d for a 32-bit one. */
static void regname(FILE *out, const IrFunc *f, int v) {
    fprintf(out, "%s%d", (f->wide && v >= 0 && f->wide[v]) ? "w" : "v", v);
}

/* --ir-after's dump: --ir's, with phis and, after each block's label, the control
 * flow: `  ; preds L0 L3 ; idom L0 ; df L1` (- for an empty list or the entry's idom),
 * or `  ; unreachable`. --ir and --ir-legal keep their output (cfg 0). */
static void dump_blocks(FILE *out, Block **v, int n) {
    if (!n)
        fputc('-', out);
    for (int i = 0; i < n; i++)
        fprintf(out, "%sL%d", i ? " " : "", v[i]->id);
}
static void dump_label(const Block *b, FILE *out, int cfg) {
    fprintf(out, "L%d:\n", b->id);
    if (!cfg || b->rpo < 0) {
        if (cfg)
            fprintf(out, "  ; unreachable\n");
        return;
    }
    fprintf(out, "  ; preds ");
    dump_blocks(out, b->preds, b->npreds);
    fprintf(out, " ; idom ");
    if (b->idom)
        fprintf(out, "L%d", b->idom->id);
    else
        fputc('-', out);
    fprintf(out, " ; df ");
    dump_blocks(out, b->df, b->ndf);
    fputc('\n', out);
}

static void ir_dump_prog(const IrProgram *prog, FILE *out, int cfg) {
    for (IrFunc *f = prog->funcs; f; f = f->next) {
        fprintf(out, "func %s params %d slots %d vregs %d\n", f->name, f->nparams, f->nslots,
                f->nvregs);
        for (Block *b = f->blocks; b; b = b->next) {
            dump_label(b, out, cfg);
            for (IrInst *i = b->first; i; i = i->next) {
                fprintf(out, "  ");
                switch (i->op) {
                case IR_CONST:
                    regname(out, f, i->d);
                    fprintf(out, " = const %lld\n", (long long)i->imm);
                    break;
                case IR_COPY:
                    regname(out, f, i->d);
                    fprintf(out, " = ");
                    regname(out, f, i->a);
                    fputc('\n', out);
                    break;
                case IR_SLOT:
                    regname(out, f, i->d);
                    fprintf(out, " = slot %d\n", i->slot);
                    break;
                case IR_GLOBAL:
                    regname(out, f, i->d);
                    fprintf(out, " = global %s\n", i->sym);
                    break;
                case IR_LOAD:
                    regname(out, f, i->d);
                    fprintf(out, " = load%d [", i->size);
                    regname(out, f, i->a);
                    fprintf(out, "+%d]%s%s\n", (int)i->imm, i->is_signed ? " signed" : "",
                            i->is_volatile ? " volatile" : "");
                    break;
                case IR_SEXT:
                case IR_ZEXT:
                    regname(out, f, i->d);
                    fprintf(out, " = %s%d ", op_name(i->op), (int)i->size);
                    regname(out, f, i->a);
                    fputc('\n', out);
                    break;
                case IR_STORE:
                    fprintf(out, "store%d [" , i->size);
                    regname(out, f, i->a);
                    fprintf(out, "+%d] ", (int)i->imm);
                    regname(out, f, i->b);
                    fprintf(out, "%s\n", i->is_volatile ? " volatile" : "");
                    break;
                case IR_MEMCPY:
                    fprintf(out, "memcpy%d [v%d] [v%d] %d\n", i->size, i->a, i->b, (int)i->imm);
                    break;
                case IR_ZERO:
                    fprintf(out, "zero%d [v%d] %d\n", i->size, i->a, (int)i->imm);
                    break;
                case IR_CALL:
                    if (i->d >= 0) {
                        regname(out, f, i->d);
                        fputc(' ', out);
                    }
                    fprintf(out, "call %s(", i->sym);
                    for (int k = 0; k < i->nargs; k++) {
                        fprintf(out, "%s", k ? ", " : "");
                        regname(out, f, i->args[k]);
                    }
                    fprintf(out, ")\n");
                    break;
                case IR_CALLI: /* call through a function pointer */
                    if (i->d >= 0) {
                        regname(out, f, i->d);
                        fputc(' ', out);
                    }
                    fprintf(out, "calli ");
                    regname(out, f, i->a);
                    fprintf(out, "(");
                    for (int k = 0; k < i->nargs; k++) {
                        fprintf(out, "%s", k ? ", " : "");
                        regname(out, f, i->args[k]);
                    }
                    fprintf(out, ")\n");
                    break;
                case IR_VASTART: /* the address just past the named parameters' words */
                    regname(out, f, i->d);
                    fprintf(out, " = vastart\n");
                    break;
                case IR_RET:
                    if (i->a >= 0) {
                        fprintf(out, "ret ");
                        regname(out, f, i->a);
                        fputc('\n', out);
                    } else if (i->d2 >= 0) {
                        fprintf(out, "ret ");
                        regname(out, f, i->d2);
                        fputc('\n', out);
                    } else
                        fprintf(out, "ret\n");
                    break;
                case IR_JMP:
                    fprintf(out, "jump L%d\n", i->target->id);
                    break;
                case IR_BR:
                    fprintf(out, "br ");
                    regname(out, f, i->a);
                    fprintf(out, " L%d L%d\n", i->target->id, i->target2->id);
                    break;
                case IR_PHI: /* v40 = phi [L1 v5] [L3 v39] */
                    regname(out, f, i->d);
                    fprintf(out, " = phi");
                    for (int k = 0; k < i->nargs; k++) {
                        fprintf(out, " [L%d ", i->from[k]->id);
                        regname(out, f, i->args[k]);
                        fputc(']', out);
                    }
                    fputc('\n', out);
                    break;
                default:
                    if (i->d >= 0 && i->b >= 0) {
                        regname(out, f, i->d);
                        fprintf(out, " = ");
                        regname(out, f, i->a);
                        fprintf(out, " %s ", op_name(i->op));
                        regname(out, f, i->b);
                        fputc('\n', out);
                    } else if (i->d >= 0) {
                        regname(out, f, i->d);
                        fprintf(out, " = %s ", op_name(i->op));
                        regname(out, f, i->a);
                        fputc('\n', out);
                    } else
                        fprintf(out, "%s\n", op_name(i->op));
                }
            }
        }
    }
    for (IrGlobal *g = prog->globals; g; g = g->next)
        fprintf(out, "global %s size %d align %d\n", g->name, g->size, g->align);
}

void ir_dump(const IrProgram *prog, FILE *out) {
    ir_dump_prog(prog, out, 0);
}

void ir_dump_cfg(const IrProgram *prog, FILE *out) {
    ir_dump_prog(prog, out, 1);
}
