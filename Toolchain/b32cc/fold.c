/* constant folding, copy propagation, dead code. */
#include <stdlib.h>
#include <string.h>
#include "b32cc.h"

/* The reads[] buffer ir_inst_regs fills, big enough for the function's largest instruction
 *: a phi takes one arg per predecessor block, so a wide switch needs more than a
 * fixed buffer. The caller frees it. */
static int *reads_new(IrFunc *f) {
    int nmax = 0;
    for (Block *b = f->blocks; b; b = b->next)
        for (IrInst *i = b->first; i; i = i->next)
            if (i->nargs > nmax)
                nmax = i->nargs;
    return xmalloc((size_t)(nmax + 2) * sizeof(int)); /* +2: the most non-args reads (ir.c's note) */
}

/* The number of writes to each vreg; a parameter counts as written once. */
static int *reg_ndefs(IrFunc *f) {
    int *n = xcalloc((size_t)f->nvregs, sizeof *n);
    for (int k = 0; k < f->nparams; k++)
        n[f->params[k]] = 1;
    int writes[2], nwrites, nreads;
    int *reads = reads_new(f);
    for (Block *b = f->blocks; b; b = b->next)
        for (IrInst *i = b->first; i; i = i->next) {
            ir_inst_regs(i, writes, &nwrites, reads, &nreads);
            for (int t = 0; t < nwrites; t++)
                n[writes[t]]++;
        }
    free(reads);
    return n;
}

/* Rewrite the instruction as `d = const r`, dropping the fields the op used to read. */
static void to_const(IrInst *i, uint32_t r) {
    i->op = IR_CONST;
    i->imm = (int64_t)(uint32_t)r;
    i->a = i->b = -1;
    i->size = 0;
    i->is_signed = 0;
}

/* Rewrite the instruction as `d = copy x`. */
static void to_copy(IrInst *i, int x) {
    i->op = IR_COPY;
    i->a = x;
    i->b = -1;
    i->imm = 0;
    i->size = 0;
    i->is_signed = 0;
}

/* The table of the doc: R for `d = op` with the reads (a, b in reads[]), 0 in ok when the value
 * must not be computed (a zero division or modulus, INT_MIN / -1, a shift of 32 or more). */
static uint32_t fold_value(IrOp op, int size, uint32_t a, uint32_t b, int *ok) {
    *ok = 1;
    uint32_t r = 0;
    switch (op) {
    case IR_COPY: r = a; break;
    case IR_ADD: r = a + b; break;
    case IR_SUB: r = a - b; break;
    case IR_MUL: r = a * b; break;
    case IR_DIVS:
    case IR_MODS:
        if (b == 0 || (a == 0x80000000u && b == 0xffffffffu))
            *ok = 0;
        else
            r = (uint32_t)(op == IR_DIVS ? (int32_t)a / (int32_t)b : (int32_t)a % (int32_t)b);
        break;
    case IR_DIVU:
    case IR_MODU:
        if (b == 0)
            *ok = 0;
        else
            r = op == IR_DIVU ? a / b : a % b;
        break;
    case IR_AND: r = a & b; break;
    case IR_OR: r = a | b; break;
    case IR_XOR: r = a ^ b; break;
    case IR_SHL:
    case IR_SHR:
    case IR_SAR:
        if (b >= 32)
            *ok = 0;
        else
            r = op == IR_SHL
                      ? a << b
                      : op == IR_SHR ? a >> b
                                     : (uint32_t)((int32_t)a >> b);
        break;
    case IR_MULHU: r = (uint32_t)(((uint64_t)a * b) >> 32); break;
    case IR_EQ: r = a == b; break;
    case IR_NE: r = a != b; break;
    case IR_LTS: r = (int32_t)a < (int32_t)b; break;
    case IR_LES: r = (int32_t)a <= (int32_t)b; break;
    case IR_LTU: r = a < b; break;
    case IR_LEU: r = a <= b; break;
    case IR_NEG: r = 0u - a; break;
    case IR_NOT: r = ~a; break;
    case IR_SEXT:
        if (size == 1)
            r = (uint32_t)(int8_t)a;
        else if (size == 2)
            r = (uint32_t)(int16_t)a;
        else
            *ok = 0;
        break;
    case IR_ZEXT:
        if (size == 1)
            r = a & 0xffu;
        else if (size == 2)
            r = a & 0xffffu;
        else
            *ok = 0;
        break;
    default: *ok = 0; break;
    }
    return r;
}

/* fold: an instruction whose reads are all constants becomes `d = const R`; with one operand
 * constant the identities (x + 0, 0 + x, x - 0, x | 0, 0 | x, x ^ 0, 0 ^ x, x << 0, x >> 0, x * 1,
 * 1 * x, x & 0xffffffff, 0xffffffff & x -> d = copy x; x * 0, 0 * x, x & 0, 0 & x -> d = const 0);
 * br c L1 L2 with c a constant becomes jump L1 or L2, and the phi arguments of the not-taken block
 * from this block are dropped. */
static void drop_unreachable(IrFunc *f);

void fold_pass(IrFunc *f) {
    if (!f->blocks)
        return;
    int *ndefs = reg_ndefs(f);
    int *kc = xcalloc((size_t)f->nvregs, sizeof *kc); /* 1: the register holds a constant */
    uint32_t *kv = xmalloc((size_t)f->nvregs * sizeof *kv);
    for (Block *b = f->blocks; b; b = b->next)
        for (IrInst *i = b->first; i; i = i->next)
            if (i->op == IR_CONST && ndefs[i->d] == 1) {
                kc[i->d] = 1;
                kv[i->d] = (uint32_t)i->imm;
            }
    int writes[2], nwrites, nreads;
    int *reads = reads_new(f);
    for (int bi = 0; bi < f->nreach; bi++) {
        Block *b = f->rpo_order[bi];
        for (IrInst *i = b->first; i; i = i->next) {
            ir_inst_regs(i, writes, &nwrites, reads, &nreads);
            int all = nreads > 0;
            for (int t = 0; t < nreads && all; t++)
                if (!kc[reads[t]])
                    all = 0;
            if (all) {
                int ok = 0;
                uint32_t r = fold_value(i->op, i->size, nreads > 0 ? kv[reads[0]] : 0,
                                        nreads > 1 ? kv[reads[1]] : 0, &ok);
                if (ok) {
                    to_const(i, r);
                    if (ndefs[i->d] == 1) {
                        kc[i->d] = 1;
                        kv[i->d] = r;
                    }
                    continue;
                }
            }
            /* one operand a constant: the identities */
            if (nreads == 2 && kc[reads[0]] != kc[reads[1]]) {
                int x = kc[reads[0]] ? reads[1] : reads[0]; /* the non-constant */
                uint32_t c = kc[reads[0]] ? kv[reads[0]] : kv[reads[1]];
                int copy = 0, zero = 0;
                switch (i->op) {
                case IR_ADD: if (c == 0) copy = 1; break;
                case IR_SUB:
                case IR_SHL:
                case IR_SHR:
                case IR_SAR:
                    if (!kc[reads[0]] && c == 0) /* x - 0, x << 0, x >> 0 */
                        copy = 1;
                    break;
                case IR_MUL:
                    if (c == 1) copy = 1;
                    else if (c == 0) zero = 1;
                    break;
                case IR_OR:
                case IR_XOR: if (c == 0) copy = 1; break;
                case IR_AND:
                    if (c == 0xffffffffu) copy = 1;
                    else if (c == 0) zero = 1;
                    break;
                default: break;
                }
                if (copy) {
                    to_copy(i, x);
                    continue;
                }
                if (zero) {
                    to_const(i, 0);
                    if (ndefs[i->d] == 1) {
                        kc[i->d] = 1;
                        kv[i->d] = 0;
                    }
                }
            }
            /* a branch on a constant becomes a jump */
            if (i->op == IR_BR && i->a >= 0 && kc[i->a]) {
                Block *t = kv[i->a] ? i->target : i->target2;
                i->op = IR_JMP;
                i->target = t;
                i->target2 = NULL;
                i->a = -1;
            }
        }
    }
    free(reads);
    free(kc);
    free(kv);
    free(ndefs);
    drop_unreachable(f);
}

/* The read fields of each op (the same table as ir_inst_regs, for replacing the reads). */
enum { R_D2 = 1, R_A = 2, R_B = 4, R_ARGS = 8 };
static const int copy_read_fields[] = {
    [IR_COPY] = R_A, [IR_NEG] = R_A, [IR_NOT] = R_A, [IR_SEXT] = R_A, [IR_ZEXT] = R_A,
    [IR_SEXT64] = R_A, [IR_ZEXT64] = R_A, [IR_TRUNC64] = R_A, [IR_LOAD] = R_A,
    [IR_ZERO] = R_A, [IR_BR] = R_A,
    [IR_ADD] = R_A | R_B, [IR_SUB] = R_A | R_B, [IR_MUL] = R_A | R_B,
    [IR_DIVS] = R_A | R_B, [IR_DIVU] = R_A | R_B, [IR_MODS] = R_A | R_B, [IR_MODU] = R_A | R_B,
    [IR_AND] = R_A | R_B, [IR_OR] = R_A | R_B, [IR_XOR] = R_A | R_B, [IR_SHL] = R_A | R_B,
    [IR_SHR] = R_A | R_B, [IR_SAR] = R_A | R_B, [IR_MULHU] = R_A | R_B, [IR_EQ] = R_A | R_B,
    [IR_NE] = R_A | R_B, [IR_LTS] = R_A | R_B, [IR_LES] = R_A | R_B, [IR_LTU] = R_A | R_B,
    [IR_LEU] = R_A | R_B,
    [IR_STORE] = R_A | R_B, [IR_MEMCPY] = R_A | R_B,
    [IR_CALL] = R_ARGS, [IR_CALLI] = R_A | R_ARGS, [IR_RET] = R_A | R_D2, [IR_PHI] = R_ARGS,
    [IR_SETSP] = R_A,
};

/* The read's register reads map[*v] instead, following the chains; -1 (an absent field) is kept. */
static void repl(int *v, const int *map, int nvregs) {
    if (*v < 0)
        return;
    int h = 0;
    while (map[*v] >= 0 && h++ < nvregs)
        *v = map[*v];
}

/* copy: a phi whose arguments are all the same register s, s defined once or d itself, becomes
 * d = copy s; then every d = copy s with both defined once is removed and every read of d reads s
 * instead, following the chains. ndefs is counted at the pass's start. */
void copy_pass(IrFunc *f) {
    if (!f->blocks)
        return;
    int *ndefs = reg_ndefs(f);
    int *map = xmalloc((size_t)f->nvregs * sizeof *map); /* map[d] = s for the d = copy s removed; -1: none */
    for (int v = 0; v < f->nvregs; v++)
        map[v] = -1;
    for (Block *b = f->blocks; b; b = b->next)
        for (IrInst *i = b->first; i && i->op == IR_PHI; i = i->next) {
            int s = -1, same = i->nargs > 0;
            for (int k = 0; k < i->nargs; k++)
                if (k == 0)
                    s = i->args[k];
                else if (i->args[k] != s)
                    same = 0;
            if (same && (ndefs[s] == 1 || s == i->d)) {
                i->op = IR_COPY;
                i->a = s;
                i->b = -1;
                i->nargs = 0;
                free(i->from);
                i->from = NULL;
                i->imm = 0;
                i->size = 0;
            }
        }
    for (Block *b = f->blocks; b; b = b->next)
        for (IrInst *i = b->first; i; i = i->next)
            if (i->op == IR_COPY && i->d >= 0 && ndefs[i->d] == 1 && i->a >= 0 &&
                ndefs[i->a] == 1)
                map[i->d] = i->a;
    for (Block *b = f->blocks; b; b = b->next)
        for (IrInst *i = b->first; i; i = i->next) {
            int m = copy_read_fields[i->op];
            if (m & R_A)
                repl(&i->a, map, f->nvregs);
            if (m & R_B)
                repl(&i->b, map, f->nvregs);
            if (m & R_D2)
                repl(&i->d2, map, f->nvregs);
            if (m & R_ARGS)
                for (int k = 0; k < i->nargs; k++)
                    repl(&i->args[k], map, f->nvregs);
        }
    for (Block *b = f->blocks; b; b = b->next) {
        IrInst *prev = NULL;
        for (IrInst *i = b->first; i;) {
            IrInst *n = i->next;
            if (i->op == IR_COPY && i->d >= 0 && map[i->d] >= 0) {
                free(i);
                if (prev)
                    prev->next = n;
                else
                    b->first = n;
                if (!n)
                    b->last = prev;
            } else
                prev = i;
            i = n;
        }
    }
    free(map);
    free(ndefs);
}

/* dce: live is first the IR_STORE, IR_MEMCPY, IR_ZERO, IR_CALL, IR_CALLI, IR_RET, IR_JMP, IR_BR
 * and the volatile IR_LOAD; then, until nothing changes, every writer of a register a live
 * instruction reads; the rest is removed; then the unreachable blocks, as unreach does. */
/* The unreachable blocks drop, as unreach does, and so do the phi arguments that no longer come
 * from a predecessor (a folded branch may have left blocks unreachable in a cascade). */
static int *pred_mark; /* block id -> 1 while the block is a pred of the block being
                        * cleaned; zeroed on the way out, so it survives between calls */
static int pred_mark_cap;

static void drop_unreachable(IrFunc *f) {
    f->cfg_ok = 0; /* blocks drop; the ir_cfg below recomputes */
    int maxid = 0; /* over all the blocks, the dropped ones included - a phi may still
                    * name one; pred_mark is sized by the block-id space, as ever_buf is */
    for (Block *b = f->blocks; b; b = b->next)
        if (b->id > maxid)
            maxid = b->id;
    if (maxid + 1 > pred_mark_cap) {
        int old = pred_mark_cap;
        pred_mark_cap = maxid + 1;
        pred_mark = realloc(pred_mark, (size_t)pred_mark_cap * sizeof *pred_mark);
        if (!pred_mark)
            fatal("out of memory");
        memset(pred_mark + old, 0, (size_t)(pred_mark_cap - old) * sizeof *pred_mark);
    }
    for (Block **p = &f->blocks; *p; )
        if ((*p)->rpo < 0)
            *p = (*p)->next;
        else
            p = &(*p)->next;
    ir_cfg(f); /* the predecessors of the kept blocks, after the drops */
    for (Block *b = f->blocks; b; b = b->next) {
        for (int k = 0; k < b->npreds; k++) /* mark this block's preds once, so each phi
                                             * arg is an O(1) test - the is_pred scan per arg
                                             * was 8e9 steps at inline_or 2000 */
            pred_mark[b->preds[k]->id] = 1;
        for (IrInst *i = b->first; i; i = i->next)
            if (i->op == IR_PHI) {
                int n = 0;
                for (int k = 0; k < i->nargs; k++)
                    if (pred_mark[i->from[k]->id]) {
                        i->args[n] = i->args[k];
                        i->from[n] = i->from[k];
                        n++;
                    }
                i->nargs = n;
            }
        for (int k = 0; k < b->npreds; k++)
            pred_mark[b->preds[k]->id] = 0;
    }
}

void dce_pass(IrFunc *f) {
    if (!f->blocks)
        return;
    int ninst = 0;
    for (Block *b = f->blocks; b; b = b->next)
        for (IrInst *i = b->first; i; i = i->next)
            ninst++;
    unsigned char *live = xcalloc((size_t)ninst, 1);
    intptr_t *inst = xmalloc((size_t)ninst * sizeof *inst);
    int writes[2], nwrites, nreads;
    int *reads = reads_new(f);
    int idx = 0;
    for (Block *b = f->blocks; b; b = b->next)
        for (IrInst *i = b->first; i; i = i->next) {
            inst[idx] = (intptr_t)i;
            ir_inst_regs(i, writes, &nwrites, reads, &nreads);
            if (i->op == IR_STORE || i->op == IR_MEMCPY || i->op == IR_ZERO || i->op == IR_CALL ||
                i->op == IR_CALLI || i->op == IR_RET || i->op == IR_JMP || i->op == IR_BR ||
                i->op == IR_SETSP || /* it moves the stack pointer */
                (i->op == IR_LOAD && i->is_volatile))
                live[idx] = 1;
            idx++;
        }
    /* the writers of each register, by instruction index */
    int *wcount = xcalloc((size_t)f->nvregs, sizeof *wcount);
    for (int t = 0; t < ninst; t++) {
        IrInst *i = (IrInst *)(intptr_t)inst[t];
        ir_inst_regs(i, writes, &nwrites, reads, &nreads);
        for (int k = 0; k < nwrites; k++)
            wcount[writes[k]]++;
    }
    int *woff = xmalloc((size_t)f->nvregs * sizeof *woff);
    for (int v = 0; v < f->nvregs; v++)
        woff[v] = v == 0 ? 0 : woff[v - 1] + wcount[v - 1];
    int nwrite = f->nvregs ? woff[f->nvregs - 1] + wcount[f->nvregs - 1] : 1;
    int *writers = xmalloc((size_t)nwrite * sizeof *writers);
    int *wpos = xmalloc((size_t)f->nvregs * sizeof *wpos);
    memcpy(wpos, woff, (size_t)f->nvregs * sizeof *wpos);
    for (int t = 0; t < ninst; t++) {
        IrInst *i = (IrInst *)(intptr_t)inst[t];
        ir_inst_regs(i, writes, &nwrites, reads, &nreads);
        for (int k = 0; k < nwrites; k++)
            writers[wpos[writes[k]]++] = t;
    }
    free(wpos);
    int changed = 1;
    /* the scan runs backwards so liveness propagates to lower indices in one sweep */
    while (changed) {
        changed = 0;
        for (int t = ninst - 1; t >= 0; t--) {
            if (!live[t])
                continue;
            IrInst *i = (IrInst *)(intptr_t)inst[t];
            ir_inst_regs(i, writes, &nwrites, reads, &nreads);
            for (int k = 0; k < nreads; k++) {
                int o = woff[reads[k]];
                for (int w = 0; w < wcount[reads[k]]; w++) {
                    int t2 = writers[o + w];
                    if (!live[t2])
                        live[t2] = 1, changed = 1;
                }
            }
        }
    }
    free(inst);
    free(reads);
    /* the dead instructions are removed; t is their index at the pass's start, for each block
     * (the blocks' lists shrink as the removal goes, so the index is not counted again). */
    int nblocks = 0;
    for (Block *b = f->blocks; b; b = b->next)
        nblocks++;
    int *base = xcalloc((size_t)nblocks, sizeof *base);
    {
        int k = 0, tot = 0;
        for (Block *b = f->blocks; b; b = b->next) {
            base[k++] = tot;
            for (IrInst *i = b->first; i; i = i->next)
                tot++;
        }
    }
    {
        int k = 0;
        for (Block *b = f->blocks; b; b = b->next, k++) {
            IrInst *prev = NULL;
            int t = base[k];
            for (IrInst *i = b->first; i;) {
                IrInst *n = i->next;
                if (!live[t++]) {
                    free(i);
                    if (prev)
                        prev->next = n;
                    else
                        b->first = n;
                    if (!n)
                        b->last = prev;
                } else
                    prev = i;
                i = n;
            }
        }
    }
    free(base);
    free(live);
    free(wcount);
    free(woff);
    free(writers);
    drop_unreachable(f);
}


