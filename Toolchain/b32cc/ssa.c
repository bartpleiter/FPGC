/* unreachable blocks, mem2reg, out of SSA.
 *
 * unreach: the blocks the entry can't reach drop (a goto to a label at the very start
 * is the one case that puts a predecessor on the entry: a new empty block in front,
 * holding a jump to it, becomes the entry).
 * mem2reg: a local whose address only loads and stores its own words becomes a
 * variable per word; Cytron's frontiers get a phi, a dominator-tree walk pushes the
 * values on a stack per variable and fills the phi arguments; the slot, its loads
 * and its stores of a value defined once drop or become copies.
 * unssa: isel knows no phis: each phi's per-edge value goes to a copy in the
 * predecessor, through a temporary per phi (a direct d = a_k copy would be wrong
 * when phis read each other, the swap problem, or when d is read on another edge
 * out of the predecessor, the lost copy).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "b32cc.h"

int ir_trace = 0; /* --ir-trace: mem2reg prints one line to stderr per promoted variable */

void ssa_unreach(IrFunc *f) {
    f->cfg_ok = 0; /* blocks drop and an entry may go in front */
    for (Block **p = &f->blocks; *p; ) { /* a block the entry can't reach drops */
        if ((*p)->rpo < 0)
            *p = (*p)->next;
        else
            p = &(*p)->next;
    }
    for (Block *b = f->blocks; b; b = b->next) { /* phi arguments of dropped blocks drop too */
        for (IrInst *i = b->first; i; i = i->next)
            if (i->op == IR_PHI) {
                int n = 0;
                for (int k = 0; k < i->nargs; k++)
                    if (i->from[k]->rpo >= 0) { /* the drop loop above unlinked
                         * exactly the rpo < 0 blocks, so rpo >= 0 is block membership.
                         * The old in_blocks() scanned the whole block list per phi
                         * argument: a merge phi with n arguments cost O(n^2) -- the
                         * 65536-pred merge of a && chain spent 8.7 s here. */
                        i->args[n] = i->args[k];
                        i->from[n] = i->from[k];
                        n++;
                    }
                i->nargs = n;
            }
    }
    if (f->blocks && f->blocks->npreds) { /* a jump to the start: an entry in front of it */
        Block *old_last = f->last_block;
        Block *b0 = ir_new_block(f);
        IrInst *j = ir_emit(b0, IR_JMP);
        j->target = f->blocks;
        b0->next = f->blocks;
        f->blocks = b0;
        old_last->next = NULL;
        f->last_block = old_last;
    }
}

/* mem2reg and unssa. A slot's word (a size-4 access, an offset a
 * multiple of 4, within 64 bytes) becomes a variable, and a slot of size 1 or 2
 * (offset 0) one narrow variable, when every read of every register born of
 * `v = slot K` is the address of a non-volatile load or store. One --ir-trace line
 * to stderr per variable, in slot order. Step 3: the word variables get their
 * values, and the narrow ones' loads become sext or zext of the slot's size. */

struct M2r {
    IrFunc *f;
    int nv0;             /* the vregs before this pass: vslot's range */
    int maxid;           /* the highest block id + 1: ever's range */
    int *ndefs;          /* each vreg's definitions, before the pass */
    int *vslot;          /* v = slot K: K, -1 when not a promoted slot's register */
    int *var_at;         /* the variable of (slot K, word w): [K * 16 + w], -1 when none */
    int nvars;
    int *v_slot, *v_word, *v_size; /* each variable: its slot, word, the slot's size */
    int *vinit;          /* the variable's const 0, in the entry */
    int **stk, *stk_n; /* each variable's value stack: the top is stk_n - 1 */
    int nphis, phis_cap;
    Block **phi_block;
    IrInst **phi_inst;
    int *phi_var;
    int *ever;           /* the phi worklists' stamps: block id -> the variable + 1 */
    int *phi_head;       /* block id -> the block's first phi's index, -1 when none */
    int *phi_next;       /* per phi: the next phi of the same block's index, -1 at the end */
};

static IrInst *inst_prepend(Block *b, IrOp op) { /* before b->first (a block has none before) */
    IrInst *i = xcalloc(1, sizeof *i);
    i->op = op;
    i->d = i->a = i->b = i->d2 = -1;
    i->next = b->first;
    b->first = i;
    if (!b->last)
        b->last = i;
    return i;
}

static void inst_unlink(Block *b, IrInst *prev, IrInst *i) {
    if (prev)
        prev->next = i->next;
    else
        b->first = i->next;
    if (i == b->last)
        b->last = prev;
    free(i); /* nothing else holds an IrInst* outside the block chains */
}

static void m2r_push(struct M2r *m, int x, int v) {
    m->stk[x] = realloc(m->stk[x], (size_t)(m->stk_n[x] + 1) * sizeof v);
    if (!m->stk[x])
        fatal("out of memory");
    m->stk[x][m->stk_n[x]++] = v;
}

/* the load or store's variable: its address a a promoted slot's register; -1 when not one */
static int m2r_addrvar(const struct M2r *m, IrInst *i) {
    int v = i->a, k, w;
    if (v < 0 || v >= m->nv0 || m->vslot[v] < 0)
        return -1;
    /* imm/4 with imm >= 0: >= 16 iff >= 64; the shift replaces a 64-bit
     * divide call (b32cc has no strength reduction for constant divisors). */
    if (i->imm < 0 || i->imm >= 64)
        return -1;
    k = m->vslot[v];
    w = (int)(i->imm >> 2); /* a narrow access has offset 0 */
    return m->var_at[k * 16 + w];
}

static int m2r_phi_has(const struct M2r *m, int x, Block *b) { /* the block's list, not all phis */
    for (int p = m->phi_head[b->id]; p >= 0; p = m->phi_next[p])
        if (m->phi_var[p] == x)
            return 1;
    return 0;
}

/* put variable x's phi at b's start: nargs = npreds, from the preds, the args by the renaming */
static void m2r_phi_add(struct M2r *m, int x, Block *b) {
    IrInst *pi = inst_prepend(b, IR_PHI);
    pi->d = ir_new_vreg(m->f);
    pi->nargs = b->npreds;
    pi->from = xmalloc((size_t)b->npreds * sizeof *pi->from);
    if (!pi->from)
        fatal("out of memory");
    memcpy(pi->from, b->preds, (size_t)b->npreds * sizeof *pi->from);
    pi->args = xcalloc((size_t)b->npreds, sizeof *pi->args);
    if (m->nphis == m->phis_cap) {
        m->phis_cap = m->phis_cap ? 2 * m->phis_cap : 8;
        m->phi_block = realloc(m->phi_block, (size_t)m->phis_cap * sizeof *m->phi_block);
        m->phi_inst = realloc(m->phi_inst, (size_t)m->phis_cap * sizeof *m->phi_inst);
        m->phi_var = realloc(m->phi_var, (size_t)m->phis_cap * sizeof *m->phi_var);
        m->phi_next = realloc(m->phi_next, (size_t)m->phis_cap * sizeof *m->phi_next);
        if (!m->phi_block || !m->phi_inst || !m->phi_var || !m->phi_next)
            fatal("out of memory");
    }
    m->phi_block[m->nphis] = b;
    m->phi_inst[m->nphis] = pi;
    m->phi_var[m->nphis] = x;
    m->phi_next[m->nphis] = m->phi_head[b->id]; /* the block's phi list */
    m->phi_head[b->id] = m->nphis;
    m->nphis++;
}

/* the renaming, the doc's five steps: a walk of the dominator tree from the entry */
static void m2r_rename(struct M2r *m, Block *b) {
    /* the stack levels at the block's entry: children overwrite nothing of theirs, and step 5
     * pops back to them. A per-call buffer, because a child call must not clobber its parent's */
    int *base = xmalloc((size_t)m->nvars * sizeof *base);
    for (int x = 0; x < m->nvars; x++)
        base[x] = m->stk_n[x];
    for (int p = m->phi_head[b->id]; p >= 0; p = m->phi_next[p]) /* step 1: the block's phis */
        m2r_push(m, m->phi_var[p], m->phi_inst[p]->d);
    IrInst *prev = NULL; /* the last live instruction before i (unlinking must not move it) */
    for (IrInst *i = b->first; i; ) { /* step 2: an unlinked inst's next still walks on */
        IrInst *nx = i->next; /* grab next first: inst_unlink frees the inst */
        if (i->op == IR_SLOT && i->d < m->nv0 && m->vslot[i->d] >= 0) {
            inst_unlink(b, prev, i); /* the promoted slot's address: gone */
            i = nx;
            continue;
        }
        int x = (i->op == IR_LOAD || i->op == IR_STORE) ? m2r_addrvar(m, i) : -1;
        if (x < 0) {
            prev = i;
            i = nx;
            continue;
        }
        if (i->op == IR_LOAD) {
            i->op = i->size < 4 ? (i->is_signed ? IR_SEXT : IR_ZEXT) : IR_COPY;
            i->a = m->stk[x][m->stk_n[x] - 1];
            i->imm = 0;
            if (i->op == IR_COPY) /* a narrow load keeps its size, 1 or 2 */
                i->size = 0;
            prev = i;
        } else if (m->ndefs[i->b] == 1) {
            int val = i->b;
            inst_unlink(b, prev, i);
            m2r_push(m, x, val);
        } else {
            i->d = ir_new_vreg(m->f); /* a register defined more than once: a copy keeps it */
            i->a = i->b;
            i->b = -1;
            i->op = IR_COPY;
            i->imm = 0;
            i->size = 0;
            m2r_push(m, x, i->d);
            prev = i;
        }
        i = nx;
    }
    for (int s = 0; s < b->nsuccs; s++) { /* step 3: the phi arguments, per edge */
        Block *S = b->succs[s];
        for (int k = 0; k < S->npreds; k++) /* b's positions in S's pred list (the phis'
                                             * from-arrays are copies of it), found once per
                                             * edge; scanning every arg cost 8e9 steps at
                                             * inline_or 2000 - the join's 4 s of renaming */
            if (S->preds[k] == b)
                for (int p = m->phi_head[S->id]; p >= 0; p = m->phi_next[p])
                    m->phi_inst[p]->args[k] = m->stk[m->phi_var[p]][m->stk_n[m->phi_var[p]] - 1];
    }
    for (int k = 0; k < b->nkids; k++) /* step 4 */
        m2r_rename(m, b->kids[k]);
    for (int x = 0; x < m->nvars; x++) /* step 5 */
        m->stk_n[x] = base[x];
    free(base);
}


/* the phi worklist's stamps and work array were sized m.maxid per call -- and
 * maxid is program-wide, so every function moved 60-170 KB through the heap (~760 MB
 * over a self-compile), which also fragmented the model's heap until a 73 KB request
 * found no contiguous run. They are shared now, grown once to the program's block-id
 * space after inlining, and released when opt_program is done. */
static int *ever_buf;
static int ever_cap;
static int *head_buf; /* the phi heads, block id -> first phi's index, -1 when none */
static int head_cap;
static Block **work_buf;
static int work_cap;

void ssa_m2r_release(void) {
    free(ever_buf);
    free(work_buf);
    free(head_buf);
    ever_buf = NULL;
    work_buf = NULL;
    head_buf = NULL;
    ever_cap = work_cap = head_cap = 0;
}

void ssa_mem2reg(IrFunc *f) {
    if (!f->blocks)
        return;
    struct M2r m = {0};
    m.f = f;
    m.nv0 = f->nvregs;
    m.maxid = 0;
    int nblk = 0;
    for (Block *b = f->blocks; b; b = b->next) { /* block ids are program-wide: the range is the highest + 1 */
        nblk++;
        if (b->id >= m.maxid)
            m.maxid = b->id + 1;
    }
    m.ndefs = xcalloc(m.nv0, sizeof *m.ndefs);
    m.vslot = xcalloc(m.nv0, sizeof *m.vslot);
    for (int v = 0; v < m.nv0; v++)
        m.vslot[v] = -1;
    m.var_at = xcalloc((size_t)f->nslots * 16, sizeof *m.var_at);
    for (int v = 0; v < f->nslots * 16; v++)
        m.var_at[v] = -1;
    for (Block *b = f->blocks; b; b = b->next)
        for (IrInst *i = b->first; i; i = i->next) { /* every vreg's definitions, before the pass */
            int writes[2], nwrites, *reads, nreads;
            reads = xmalloc((size_t)(i->nargs + 2) * sizeof *reads); /* a VLA would not do: b32cc has none */
            ir_inst_regs(i, writes, &nwrites, reads, &nreads);
            for (int t = 0; t < nwrites; t++)
                if (writes[t] < m.nv0)
                    m.ndefs[writes[t]]++;
            free(reads);
        }

    /* the promotion test, per slot: the marked words (and the narrow slots) become variables */
    int *s_word = xcalloc(f->nslots, sizeof *s_word);
    int *s_prom = xcalloc(f->nslots, sizeof *s_prom); /* promoted: a word or a narrow slot */
    int *s_mark = xcalloc((size_t)f->nslots * 16, sizeof *s_mark);
    /* the slot check in two walks over the function instead of one walk per slot */
    int *bad = xcalloc(f->nslots, sizeof *bad);
    int *nacc = xcalloc(f->nslots, sizeof *nacc);
    int *owner = xmalloc((size_t)(m.nv0 + 1) * sizeof *owner); /* the slot a vreg's address belongs to */
    for (int v = 0; v <= m.nv0; v++)
        owner[v] = -1;
    for (Block *b = f->blocks; b; b = b->next)
        for (IrInst *i = b->first; i; i = i->next) /* walk 1: the slot registers */
            if (i->op == IR_SLOT) {
                owner[i->d] = i->slot;
                if (m.ndefs[i->d] != 1) /* the slot's register is defined more than once */
                    bad[i->slot] = 1;
            }
    for (Block *b = f->blocks; b; b = b->next)
        for (IrInst *j = b->first; j; j = j->next) { /* walk 2: every read of a slot register */
            int writes[2], nwrites, *reads, nreads;
            reads = xmalloc((size_t)(j->nargs + 2) * sizeof *reads); /* as above: no VLAs in b32cc */
            ir_inst_regs(j, writes, &nwrites, reads, &nreads);
            for (int t = 0; t < nreads; t++) {
                int v = reads[t];
                int k = v <= m.nv0 ? owner[v] : -1;
                if (k < 0)
                    continue;
                int S = f->slots[k].size;
                int word = S > 0 && S <= 64 && S % 4 == 0, narrow = S == 1 || S == 2;
                if (!word && !narrow)
                    continue;
                if (j->op == IR_SLOT && j->slot == k && j->d == v)
                    continue; /* the slot's own instruction */
                if (j->op != IR_LOAD && j->op != IR_STORE) /* the address went elsewhere */
                    bad[k] = 1;
                else if (j->is_volatile || j->a != v) /* not this slot's address */
                    bad[k] = 1;
                else if (j->op == IR_STORE && j->b == v) /* the value, not the address */
                    bad[k] = 1;
                else {
                    int off = (int)j->imm;
                    if (off < 0 || off + j->size > S || j->size != (word ? 4 : S) ||
                        (word ? off % 4 : off))
                        bad[k] = 1;
                    else {
                        s_mark[k * 16 + off / 4] = 1;
                        nacc[k]++;
                    }
                }
            }
            free(reads);
        }
    free(owner);
    int nvars = 0;
    for (int k = 0; k < f->nslots; k++) {
        int S = f->slots[k].size;
        int word = S > 0 && S <= 64 && S % 4 == 0;
        if (bad[k] || nacc[k] == 0) { /* a slot never read (or only through an address) stays in place */
            continue;
        }
        s_word[k] = word;
        s_prom[k] = 1;
        if (word) {
            for (int w = 0; w * 4 < S; w++)
                if (s_mark[k * 16 + w]) {
                    nvars++;
                    if (ir_trace)
                        fprintf(stderr, "mem2reg %s: slot %d word %d\n", f->name, k, w);
                }
        } else {
            nvars++;
            if (ir_trace)
                fprintf(stderr, "mem2reg %s: slot %d narrow\n", f->name, k);
        }
    }
    free(bad);
    free(nacc);
    if (nvars == 0) { /* nothing to promote: give the scratch arrays back */
        free(m.ndefs);
        free(m.vslot);
        free(m.var_at);
        free(s_word);
        free(s_prom);
        free(s_mark);
        return;
    }

    /* the variables, in slot and word order: the word ones, and the narrow slots */
    m.nvars = nvars;
    m.v_slot = xmalloc((size_t)nvars * sizeof *m.v_slot);
    m.v_word = xmalloc((size_t)nvars * sizeof *m.v_word);
    m.v_size = xmalloc((size_t)nvars * sizeof *m.v_size);
    m.vinit = xmalloc((size_t)nvars * sizeof *m.vinit);
    m.stk = xcalloc(nvars, sizeof *m.stk); /* the stacks start empty: the pointers stay NULL */
    m.stk_n = xcalloc(nvars, sizeof *m.stk_n);
    if (!m.v_slot || !m.v_word || !m.v_size || !m.vinit || !m.stk)
        fatal("out of memory");
    int x = 0;
    for (int k = 0; k < f->nslots && x < nvars; k++) {
        if (s_word[k]) {
            for (int w = 0; w * 4 < f->slots[k].size && x < nvars; w++)
                if (s_mark[k * 16 + w]) {
                    m.v_slot[x] = k;
                    m.v_word[x] = w;
                    m.v_size[x] = f->slots[k].size;
                    m.var_at[k * 16 + w] = x;
                    x++;
                }
        } else if (s_prom[k]) { /* a narrow slot: one variable at offset 0 */
            m.v_slot[x] = k;
            m.v_word[x] = 0;
            m.v_size[x] = f->slots[k].size;
            m.var_at[k * 16] = x;
            x++;
        }
    }

    /* the promoted slots' registers: the loads and stores' addresses find their variable by them */
    for (Block *b = f->blocks; b; b = b->next)
        for (IrInst *i = b->first; i; i = i->next)
            if (i->op == IR_SLOT && s_prom[i->slot])
                m.vslot[i->d] = i->slot;

    /* the initial values: a const 0 per variable at the entry, each stack starts with it */
    Block *entry = f->blocks;
    for (x = 0; x < nvars; x++) {
        IrInst *ci = inst_prepend(entry, IR_CONST);
        ci->d = ir_new_vreg(f);
        ci->imm = 0;
        m.vinit[x] = ci->d;
        m2r_push(&m, x, ci->d);
    }

    /* the phis (Cytron et al., minimal SSA): work = the blocks with a store to x */
    if (m.maxid > ever_cap) { /* one growth to the program's id space: inlining is done by
                               * the first call, ssa_unreach adds a few ids more, the slack
                               * and the doubling below cover both */
        ever_cap = ir_ids_used() + 64;
        while (ever_cap < m.maxid + 64)
            ever_cap *= 2;
        ever_buf = mem_realloc(ever_buf, (size_t)ever_cap * sizeof *ever_buf);
        memset(ever_buf, 0, (size_t)ever_cap * sizeof *ever_buf);
    }
    m.ever = ever_buf;
    if (m.maxid > head_cap) { /* the phi heads, grown once like ever, -1 per id */
        head_cap = m.maxid > 64 ? m.maxid * 2 : 64;
        head_buf = mem_realloc(head_buf, (size_t)head_cap * sizeof *head_buf);
        for (int v = 0; v < head_cap; v++)
            head_buf[v] = -1;
    }
    m.phi_head = head_buf;
    if (nblk > work_cap) { /* the worklist holds one entry per block: never more than nblk */
        work_cap = nblk > 16 ? nblk * 2 : 16;
        work_buf = mem_realloc(work_buf, (size_t)work_cap * sizeof *work_buf);
    }
    for (x = 0; x < nvars; x++) {
        Block **work = work_buf;
        int wn = 0;
        for (Block *b = f->blocks; b; b = b->next)
            for (IrInst *i = b->first; i; i = i->next)
                if (i->op == IR_STORE && m2r_addrvar(&m, i) == x &&
                    m.ever[b->id] != x + 1) { /* one worklist entry per block */
                    m.ever[b->id] = x + 1;
                    work[wn++] = b;
                }
        while (wn) {
            Block *b = work[--wn];
            for (int d = 0; d < b->ndf; d++) {
                Block *c = b->df[d];
                if (m2r_phi_has(&m, x, c))
                    continue;
                m2r_phi_add(&m, x, c);
                if (m.ever[c->id] != x + 1) {
                    m.ever[c->id] = x + 1;
                    work[wn++] = c;
                }
            }
        }
    }
    for (Block *b = f->blocks; b; b = b->next)
        m.ever[b->id] = 0; /* the stamps die with the function; the next one starts clean */

    /* the renaming, from the entry (it has no predecessors, so no phis there) */
    m2r_rename(&m, entry);
    for (Block *b = f->blocks; b; b = b->next)
        head_buf[b->id] = -1; /* the phi heads die after the renaming read them */
    for (int v = 0; v < nvars; v++) /* the renaming stacks: nothing reads them after */
        free(m.stk[v]);
    free(m.ndefs);
    free(m.vslot);
    free(m.var_at);
    free(s_word);
    free(s_prom);
    free(s_mark);
}

/* unssa: each phi d = phi [from_k a_k] of B, a new t, in each from_k `t = copy a_k`
 * just before the terminator, and the phi in place becomes `d = copy t`. */
/* a head copy `P = t` of block b whose P is read only in b (and not
 * redefined there), and where b never writes t: t already holds the value at
 * every entry (the pred copies above), so drop the copy and read t instead.
 * A loop counter phi never qualifies: the latch reads it (outside b). */
/* per-vreg occurrence lists (every read and def, with its block) replace the
 * per-candidate whole-function walk; slot f->nvregs stands for -1 (an unused operand). */
typedef struct Occ { IrInst *i; Block *b; struct Occ *next; } Occ;

#define OCC_ADD(list, inst, blk, v) do { int s_ = (v) >= 0 ? (v) : nvs; Occ *o_ = xcalloc(1, sizeof *o_); \
        o_->i = (inst); o_->b = (blk); o_->next = (list)[s_]; (list)[s_] = o_; } while (0)

static void ssa_head_copies(IrFunc *f)
{
    int nvs = f->nvregs;
    Occ **rd = xcalloc((size_t)nvs + 1, sizeof *rd), **df = xcalloc((size_t)nvs + 1, sizeof *df);
    for (Block *o = f->blocks; o; o = o->next)
        for (IrInst *j = o->first; j; j = j->next) {
            if (j->args)
                for (int k = 0; k < j->nargs; k++)
                    OCC_ADD(rd, j, o, j->args[k]);
            OCC_ADD(rd, j, o, j->a);
            OCC_ADD(rd, j, o, j->b);
            OCC_ADD(rd, j, o, j->d2);
            OCC_ADD(df, j, o, j->d);
            OCC_ADD(df, j, o, j->d2);
        }
    for (Block *b = f->blocks; b; b = b->next) {
        IrInst *prev = NULL;
        for (IrInst *i = b->first; i && i->op == IR_COPY && i->a >= 0 && i->a != i->d; prev = i, i = i->next) {
            int P = i->d, t = i->a, skip = 0;
            int sp = P >= 0 ? P : nvs, st = t;
            for (Occ *o = rd[sp]; o && !skip; o = o->next) /* P read outside b */
                skip = o->b != b;
            for (Occ *o = df[sp]; o && !skip; o = o->next) /* P defined again in b */
                skip = o->b == b && o->i != i;
            for (Occ *o = df[st]; o && !skip; o = o->next) /* b writes t */
                skip = o->b == b && o->i != i;
            for (Occ *o = rd[st]; o && !skip; o = o->next)
                skip = o->b == b && o->i != i;
            if (skip)
                continue;
            for (IrInst *j = b->first; j; j = j->next)
                if (j != i) {
                    if (j->a == P)
                        j->a = t;
                    if (j->b == P)
                        j->b = t;
                    if (j->d2 == P)
                        j->d2 = t;
                    for (int k = 0; k < j->nargs; k++)
                        if (j->args && j->args[k] == P)
                            j->args[k] = t;
                }
            if (prev)
                prev->next = i->next;
            else
                b->first = i->next;
        }
    }
    for (int v = 0; v <= nvs; v++)
        for (int r = 0; r < 2; r++)
            for (Occ *o = r ? df[v] : rd[v]; o;) { Occ *n = o->next; free(o); o = n; }
    free(rd);
    free(df);
}

void ssa_unssa(IrFunc *f) {
    /* each block's place before its terminator is found once, in b->cut. */
    for (Block *b = f->blocks; b; b = b->next) {
        IrInst *y = b->first;
        IrInst *before = NULL;
        while (y->next)
            before = y,
            y = y->next;
        b->cut = before;
    }
    for (Block *b = f->blocks; b; b = b->next) {
        for (IrInst *i = b->first; i && i->op == IR_PHI; i = i->next) {
            int t = ir_new_vreg(f);
            for (int k = 0; k < i->nargs; k++) {
                Block *p = i->from[k];
                IrInst *c = xcalloc(1, sizeof *c);
                c->op = IR_COPY;
                c->d = t;
                c->a = i->args[k];
                c->b = -1;
                c->d2 = -1;
                IrInst *term = p->cut ? p->cut->next : p->first; /* the terminator */
                c->next = term;
                if (p->cut)
                    p->cut->next = c;
                else
                    p->first = c;
                p->cut = c; /* the next copy goes before the same terminator */
            }
            i->op = IR_COPY;
            i->a = t;
            i->nargs = 0;
        }
    }
    ssa_head_copies(f);
}
