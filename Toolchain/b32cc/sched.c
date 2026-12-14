/* sched.c: the scheduler after register allocation.
 * B32P4 stalls one cycle when an instruction reads a late result -- a read, a
 * multiply or a divide (b32emu/cycles.c, late()) -- that the instruction directly
 * ahead produced. These stalls are 7-17% of the programs' cycles. This pass
 * reorders each block's final instructions so an independent instruction sits
 * between a late result and its consumer, without changing what the block
 * computes: registers are already allocated, so an instruction moves only when
 * no register, memory or side-effect order is broken.
 *
 * Three classes of instruction:
 *   fixed  terminators, calls, pseudos and labels: they stay in place and no
 *          instruction moves across one;
 *   mem    loads and stores (and anything touching a frame object): they keep
 *          their order among themselves, but a register-only instruction may
 *          move across one when they share no register;
 *   the rest are movable.
 * Within the block, the pass is a greedy list scheduler over the dependence
 * graph (register conflicts: a read after a write, a write after a read or a
 * write; memory order; the fixed instructions), with the height (the longest
 * path to the block's end) as the priority, and one rule against stalls: when
 * the instruction ahead is a late result, a ready instruction that does not
 * read it goes first. */
#include "b32cc.h"
#include "mir.h"
#include <stdlib.h>

/* on by default since the suite passed; --no-sched turns it off */
int mir_sched = 1;

/* the late results b32cc emits: reads, multiplies and divides */
static int late_op(int op)
{
    switch (op) {
    case M_MULTS: case M_MULTUHI:
    case M_DIVS: case M_DIVU: case M_MODS: case M_MODU:
    case M_READ: case M_READB: case M_READBU: case M_READH: case M_READHU:
        return 1;
    }
    return 0;
}

/* the instructions that stay in place: the terminators, the calls, and the
 * pseudos (the frame pass has not numbered them yet; m_copy moves words via
 * their homes) */
static int fixed_op(int op)
{
    switch (op) {
    case M_JUMP: case M_JUMPR: case M_BEQ: case M_BNE:
    case M_BLT: case M_BLE: case M_BGT: case M_BGE:
    case M_BLTS: case M_BLES: case M_BGTS: case M_BGES:
    case M_HALT: case M_RET: case M_CALL: case M_CALLI:
    case M_LABEL:
        return 1;
    }
    return 0;
}

/* a load or a store: the memory order (the write-then-access stall is the
 * L1D's one address port, pipeline.md "Stalls for memory") */
static int mem_op(int op)
{
    switch (op) {
    case M_READ: case M_READB: case M_READBU: case M_READH: case M_READHU:
    case M_WRITE: case M_WRITEB: case M_WRITEH:
        return 1;
    }
    return 0;
}

/* the registers an instruction reads and writes, from the opcode table's roles
 * and the implicit ones; r0 is the constant zero and is left out */
static void regs_of(const MInst *i, unsigned *rd, unsigned *wr)
{
    const MOpInfo *info = &mops[i->op];
    unsigned r = info->imp_reads & ~1u, w = info->imp_writes & ~1u;
    for (int k = 0; k < i->n_op; k++) {
        const MOperand *o = &i->o[k];
        if (o->kind != MO_PREG || o->v == 0)
            continue;
        MRole role = info->role[k];
        if (role == MR_READ || role == MR_SRC)
            r |= 1u << o->v;
        else if (role == MR_WRITE)
            w |= 1u << o->v;
    }
    *rd = r;
    *wr = w;
}

/* schedule one segment (a run of non-fixed instructions, ins[start..start+len))
 * into out[0..len). The dependency edges are consecutive chains -- for each
 * register, the instructions that touch it in order; likewise the loads and
 * stores -- so a block of n instructions needs O(n) edges, not O(n n); the
 * chains' transitivity gives the same order as the pairwise conflicts. Then a
 * greedy list schedule: one instruction per slot, the highest ready one, unless
 * it would read a late result from the slot ahead. */
static void sched_seg(MInst **ins, unsigned *rd, unsigned *wr,
                      unsigned char *cls, unsigned char *late,
                      int start, int len, MInst **out)
{
    for (int s = 0; s < len; s++) /* a segment too short to reorder */
        out[s] = ins[start + s];
    if (len < 3)
        return;

    int cap = 33 * len + 16, ne = 0;
    int *eu = malloc((size_t)cap * sizeof *eu);
    int *ev = malloc((size_t)cap * sizeof *ev);
    int *head = malloc((size_t)len * sizeof *head);
    int *indeg = malloc((size_t)len * sizeof *indeg);
    int *height = malloc((size_t)len * sizeof *height);
    int *nxtnext = malloc((size_t)cap * sizeof *nxtnext);
    unsigned char *done = calloc((size_t)len, 1);
    if (!eu || !ev || !head || !indeg || !height || !nxtnext || !done)
        fatal("out of memory");
    int prev[16], nxt[16];
    for (int r = 0; r < 16; r++)
        prev[r] = nxt[r] = -1;
    int pm = -1; /* the previous load or store */
    for (int i = start; i < start + len; i++) { /* each instruction after the
         last writer of every register it reads, writers chained in order */
        unsigned touch = rd[i] | wr[i];
        for (int r = 0; r < 16; r++)
            if ((touch >> r) & 1) {
                if (prev[r] >= 0) { eu[ne] = prev[r]; ev[ne] = i; ne++; }
                if ((wr[i] >> r) & 1)
                    prev[r] = i;
            }
        if (cls[i] == 1) { /* memory keeps its order among the loads and stores */
            if (pm >= 0) { eu[ne] = pm; ev[ne] = i; ne++; }
            pm = i;
        }
    }
    for (int i = start + len - 1; i >= start; i--) { /* a reader that is not a
         writer stays before the next writer of the register (write-after-read) */
        unsigned only = rd[i] & ~wr[i];
        for (int r = 0; r < 16; r++)
            if ((only >> r) & 1) {
                if (nxt[r] >= 0) { eu[ne] = i; ev[ne] = nxt[r]; ne++; }
            } else if ((wr[i] >> r) & 1)
                nxt[r] = i;
    }
    for (int i = 0; i < len; i++) { head[i] = -1; indeg[i] = 0; }
    for (int e = ne - 1; e >= 0; e--) { /* the last edge first: the list reads in order */
        nxtnext[e] = head[eu[e] - start];
        head[eu[e] - start] = e;
        indeg[ev[e] - start]++;
    }
    for (int i = len - 1; i >= 0; i--) { /* the height: one cycle per edge */
        int h = 0;
        for (int e = head[i]; e >= 0; e = nxtnext[e])
            if (height[ev[e] - start] >= h)
                h = height[ev[e] - start] + 1;
        height[i] = h;
    }
    int last = -1;
    for (int s = 0; s < len; s++) {
        int pick = -1, pickh = -1;
        for (int round = 0; round < 2 && pick < 0; round++) { /* round 0: no stall */
            for (int i = 0; i < len; i++) {
                if (done[i] || indeg[i])
                    continue;
                int stall = last >= 0 && late[last] && (rd[start + i] & wr[start + last]);
                if (stall != round)
                    continue;
                if (pick < 0 || height[i] > pickh) {
                    pick = i;
                    pickh = height[i];
                }
            }
        }
        done[pick] = 1;
        last = pick;
        for (int e = head[pick]; e >= 0; e = nxtnext[e])
            indeg[ev[e] - start]--;
        out[s] = ins[start + pick];
    }
    free(eu); free(ev); free(head); free(indeg); free(height);
    free(nxtnext); free(done);
}

static void sched_block(MBlock *b)
{
    int n = 0;
    for (const MInst *i = b->first; i; i = i->next)
        n++;
    if (n < 3)
        return;

    MInst **ins = malloc((size_t)n * sizeof *ins);
    MInst **res = malloc((size_t)n * sizeof *res);
    unsigned *rd = malloc((size_t)n * sizeof *rd);
    unsigned *wr = malloc((size_t)n * sizeof *wr);
    unsigned char *cls = malloc((size_t)n * sizeof *cls); /* 2 fixed, 1 mem, 0 free */
    unsigned char *late = malloc((size_t)n * sizeof *late);
    if (!ins || !res || !rd || !wr || !cls || !late)
        fatal("out of memory");

    int k = 0;
    for (MInst *i = b->first; i; i = i->next, k++) {
        ins[k] = i;
        regs_of(i, &rd[k], &wr[k]);
        late[k] = late_op(i->op);
        int fixed = fixed_op(i->op) || mops[i->op].is_pseudo;
        int mem = mem_op(i->op);
        for (int q = 0; q < i->n_op && !mem; q++)
            if (i->o[q].kind == MO_FRAME)
                mem = 1;
        cls[k] = fixed ? 2 : mem ? 1 : 0;
    }

    /* the fixed instructions stay in place and no instruction moves across one,
     * so the block is cut into segments at them; each segment is scheduled on
     * its own (register order across a barrier is kept by the barrier's place) */
    int m = 0;
    for (int i = 0; i < n;) {
        if (cls[i] == 2) { /* fixed: a barrier, kept where it is */
            res[m++] = ins[i++];
            continue;
        }
        int j = i;
        while (j < n && cls[j] != 2)
            j++;
        sched_seg(ins, rd, wr, cls, late, i, j - i, res + m);
        m += j - i;
        i = j;
    }
    for (int s = 0; s < n - 1; s++) /* the new list, the same instructions */
        res[s]->next = res[s + 1];
    res[n - 1]->next = NULL;
    b->first = res[0];
    b->last = &res[n - 1]->next; /* the list ends at the last instruction's next */

    free(ins); free(res); free(rd); free(wr); free(cls); free(late);
}

void sched_func(MFunc *f)
{
    for (MBlock *b = f->first; b; b = b->next)
        sched_block(b);
}