/* racheck.c: --ra-check.
 * An abstract interpretation of the allocated MIR: per entry block, the set of
 * vregs each of r1..r11 may hold, and per vreg whether its home holds its
 * value. The only input is the provenance record (MInst.rec, built at isel's
 * output and kept by the allocator's rewrite): no
 * allocator liveness, graphs or tables. --ra-fault=read:N patches the Nth
 * vreg-from-register read to r12, which the checker must catch. */
#include "b32cc.h"
#include "mir.h"
#include <stdlib.h>
#include <string.h>

int mir_ra_check;        /* --ra-check */
const char *mir_ra_fault; /* --ra-fault=read:N */

#define NRA 11 /* the tracked registers r1..r11 (the allocator keeps vregs there) */

REC *rec_new(int kind)
{
    REC *r = xcalloc(1, sizeof *r);
    r->kind = kind;
    return r;
}

/* mir_ra_record: the record of every instruction at isel's output. A vreg
 * operand: read, unless the opcode writes it (MR_WRITE, or M_COPY's first).
 * A home-form operand (a frame object of a vreg, offset 0): as home_role
 * (M_COPY k0 write, k1 read; M_ARG/M_ARGADDR k0 write; M_READ k0
 * read). An M_COPY whose destination is already a register (isel's value
 * loader) records its source vreg as written into that register. */
void mir_ra_record(MFunc *f)
{
    int nv = f->nvregs;
    for (MBlock *b = f->first; b; b = b->next)
        for (MInst *i = b->first; i; i = i->next) {
            REC *r = rec_new(RC_INPUT);
            for (int k = 0; k < i->n_op; k++) {
                MOperand o = i->o[k];
                int role = 0;
                if (o.kind == MO_VREG)
                    role = mops[i->op].role[k] == MR_WRITE ||
                                   (i->op == M_COPY && k == 0)
                           ? 2
                           : 1;
                else if (o.kind == MO_FRAME && o.off == 0 && o.v < nv) {
                    if (i->op == M_COPY)
                        role = k == 0 ? 2 : 1;
                    else if (i->op == M_ARG || i->op == M_ARGADDR)
                        role = k == 0 ? 2 : 0;
                    else if (i->op == M_READ && k == 0)
                        role = 1;
                } else if (i->op == M_COPY && k == 0 && o.kind == MO_PREG &&
                           o.v >= 1 && o.v <= NRA && i->o[1].kind == MO_VREG)
                    role = 2; /* the loader's destination takes the source's value */
                if (role && r->n < 4) {
                    r->pos[r->n] = k;
                    r->v[r->n] = o.kind == MO_PREG ? i->o[1].v : o.v;
                    r->w[r->n] = role == 2;
                    r->n++;
                }
            }
            i->rec = r;
        }
}

/* mir_ra_fault: the Nth recorded read of a vreg from a register reads r12
 * instead (counted over the program, in output order) */
static int fault_left = -1; /* -1: the switch not parsed yet */
static int fault_done;

void mir_ra_patch(MFunc *f)
{
    (void)f;
    if (!mir_ra_fault)
        return;
    if (fault_left < 0 && !fault_done) {
        if (strncmp(mir_ra_fault, "read:", 5))
            fatal("--ra-fault: only read:N is known");
        fault_left = atoi(mir_ra_fault + 5);
        if (fault_left <= 0)
            fatal("--ra-fault=read:N: N must be positive");
    }
    if (fault_done)
        return;
    for (MBlock *b = f->first; b; b = b->next)
        for (MInst *i = b->first; i; i = i->next) {
            REC *r = i->rec;
            if (!r || r->kind != RC_INPUT)
                continue;
            for (int e = 0; e < r->n; e++) {
                MOperand o = i->o[r->pos[e]];
                if (r->w[e] || o.kind != MO_PREG || o.v < 1 || o.v > NRA)
                    continue;
                if (!--fault_left) {
                    i->o[r->pos[e]] = mop_preg(12);
                    fault_done = 1;
                    return;
                }
            }
        }
}

/* the checker's state for one function: per register, the vregs it may hold
 * (W bytes, one bit per vreg), then the home-current flags, one bit per vreg.
 * only the vregs that appear in a record or an operand get a bit
 * (vidx); the rest share one dummy bit, so a state is as wide as the tracked
 * vregs, not as all of them (ifs2048: 5851 of 28699); every access is MP. */
static int W, nv, M;
static int *vidx;
#define MP(v) ((v) >= 0 && (v) < nv ? vidx[v] : M)

static int sget(unsigned char *S, int r, int v) { v = MP(v); return (S[(r) * W + (v >> 3)] >> (v & 7)) & 1; }
static void sset(unsigned char *S, int r, int v) { v = MP(v); S[r * W + (v >> 3)] |= 1 << (v & 7); }
static void sclear(unsigned char *S, int r, int v) { v = MP(v); S[r * W + (v >> 3)] &= ~(1 << (v & 7)); }
static void sfill(unsigned char *S, int r, int what)
{
    for (int k = 0; k < W; k++)
        S[r * W + k] = what;
}
#define HOMES(S) (&(S)[NRA * W])
static int hget(unsigned char *H, int v) { v = MP(v); return (H[v >> 3] >> (v & 7)) & 1; }
static void hset(unsigned char *H, int v, int x) { v = MP(v); if (x) H[v >> 3] |= 1 << (v & 7); else H[v >> 3] &= ~(1 << (v & 7)); }
static void bad(MFunc *f, int bi, int ii, int report, const char *fmt, int v, int r)
{
    if (report)
        fprintf(stderr, "ra-check: %s: block %d, instruction %d: ", f->name, bi, ii);
    else
        return;
    fprintf(stderr, fmt, v, r);
    fputc('\n', stderr);
    exit(1);
}

/* one instruction's transfer over state S (the entry state, in place). report:
 * say what failed and stop; else the walk only looks for the fixed point. */
static void do_inst(MFunc *f, MInst *i, int bi, int ii, unsigned char *S, int report)
{
    int op = i->op;
    REC *r = i->rec;
    /* reads: checked against the state before this instruction's writes */
    if (r && r->kind == RC_INPUT)
        for (int e = 0; e < r->n; e++) {
            if (r->w[e])
                continue;
            MOperand o = i->o[r->pos[e]];
            if (o.kind == MO_PREG) {
                if (o.v < 1 || o.v > NRA || !sget(S, o.v - 1, r->v[e]))
                    bad(f, bi, ii, report, "v%d is not in r%d", r->v[e], o.v);
            } else if (o.kind == MO_FRAME && !hget(HOMES(S), r->v[e]))
                bad(f, bi, ii, report, "v%d is not in its home", r->v[e], 0);
        }
    else if (r && r->kind == RC_LOAD) { /* the load's register holds the home's vreg, if the home is current */
        int v = i->o[0].v, rr = i->o[2].v;
        if (rr >= 1 && rr <= NRA) {
            sfill(S, rr - 1, 0);
            if (hget(HOMES(S), v))
                sset(S, rr - 1, v);
        }
    }
    /* writes: the implicit ones first, then the operands' */
    unsigned imp = mops[op].imp_writes;
    for (int rr = 1; rr <= NRA; rr++)
        if ((imp >> rr) & 1)
            sfill(S, rr - 1, 0);
    if (r && r->kind == RC_STORE) { /* the home holds its vreg when the register did hold its (or val's) value */
        int v = i->o[0].v, rr = i->o[2].v;
        hset(HOMES(S), v, rr >= 1 && rr <= NRA &&
                     (r->val < 0 /* an untracked value: it takes it */ ||
                      sget(S, rr - 1, v) || sget(S, rr - 1, r->val)));
    } else if (r && r->kind == RC_COPY) { /* a register copy: the destination's set becomes the source's */
        MOperand d = i->o[0], s = i->o[1];
        if (d.kind == MO_PREG && s.kind == MO_PREG && d.v >= 1 && d.v <= NRA && s.v >= 1 && s.v <= NRA)
            memcpy(S + (d.v - 1) * W, S + (s.v - 1) * W, W);
    } else if (!r || r->kind == RC_INPUT) /* the inserted loads and stores are the record itself */
        for (int k = 0; k < i->n_op; k++) {
            MRole ro = mops[op].role[k];
            if (ro != MR_WRITE && !(ro == MR_COPY && k == 0)) /* as home_role: a k0 copy writes */
                continue;
            MOperand o = i->o[k];
            int e = -1;
            if (r && r->kind == RC_INPUT)
                for (int x = 0; x < r->n; x++)
                    if (r->pos[x] == k && r->w[x])
                        e = x;
            if (o.kind == MO_FRAME && e >= 0) { /* a write to the vreg's home */
                if (op == M_COPY && i->o[1].kind == MO_FRAME && i->o[1].v < f->nvregs)
                    hset(HOMES(S), r->v[e], hget(HOMES(S), i->o[1].v));
                else
                    hset(HOMES(S), r->v[e], 1); /* the value comes from a place the checker does not track: it takes it */
            } else if (o.kind == MO_PREG && o.v >= 1 && o.v <= NRA) {
                if (e >= 0 && op == M_COPY && i->o[1].kind == MO_PREG &&
                    i->o[1].v >= 1 && i->o[1].v <= NRA) {
                    /* a copy-loader materialises the vreg: the source register keeps
                       its value and the home stays current; only the copy joins in */
                    memcpy(S + (o.v - 1) * W, S + (i->o[1].v - 1) * W, W);
                    sset(S, o.v - 1, r->v[e]);
                } else if (e >= 0 && op == M_COPY && i->o[1].kind == MO_FRAME &&
                    i->o[1].v == r->v[e]) {
                    /* the allocator's rewrite loads the vreg straight from its home:
                       the home stays current, the register joins it if it was */
                    sfill(S, o.v - 1, 0);
                    if (hget(HOMES(S), r->v[e]))
                        sset(S, o.v - 1, r->v[e]);
                } else if (e >= 0) { /* the operand redefines the recorded vreg */
                    int v = r->v[e];
                    sfill(S, o.v - 1, 0);
                    sset(S, o.v - 1, v);
                    for (int rr = 1; rr <= NRA; rr++)
                        if (rr != o.v)
                            sclear(S, rr - 1, v);
                    hset(HOMES(S), v, 0);
                } else
                    sfill(S, o.v - 1, 0); /* a write of unknown contents */
            }
        }
}

/* ends_branch: does the instruction end its block */
static int ends_branch(MOp op)
{
    return op == M_JUMP || op == M_RET || op == M_HALT || op == M_BR ||
           (op >= M_BREQ && op <= M_BRLEU);
}

/* the fixed point (the control-flow rule: every block operand of the
 * instructions, in order, and the next block unless the last instruction ends
 * the block): in[0] is bottom (nothing held at entry), the other blocks start
 * at top; the transfer only grows the state, so meeting the predecessors'
 * outputs from top down converges to the greatest fixed point. */
void mir_ra_run(MFunc *f)
{
    if (!mir_ra_check)
        return;
    mir_ra_patch(f);
    int nb = 0;
    for (MBlock *b = f->first; b; b = b->next)
        nb++;
    MBlock **bl = xmalloc((size_t)nb * sizeof *bl); /* C99: no VLAs */
    int bi = 0;
    /* the states track only the vregs in a record or an operand; the
     * rest share the dummy bit m (ifs2048: 5851 of 28699 tracked). */
    nv = f->nvregs;
    vidx = xmalloc((size_t)(nv ? nv : 1) * sizeof *vidx);
    unsigned char *seen = xcalloc(nv ? nv : 1, 1);
    int m = 0;
#define TK(v) if ((v) >= 0 && (v) < nv && !seen[v]) { seen[v] = 1, m++; }
    for (MBlock *b = f->first; b; b = b->next, bi++) {
        bl[bi] = b;
        for (MInst *i = b->first; i; i = i->next) {
            if (!i->rec)
                fatal("ra-check: %s: an instruction without a record", f->name);
            for (int x = 0; x < i->n_op; x++)
                if (i->o[x].kind == MO_VREG || i->o[x].kind == MO_FRAME)
                    TK(i->o[x].v);
            for (int e = 0; e < i->rec->n; e++)
                TK(i->rec->v[e]);
            TK(i->rec->val);
            if (i->rec->kind == RC_LOAD || i->rec->kind == RC_STORE)
                TK(i->o[0].v);
        }
    }
#undef TK
    M = 0;
    for (int v = 0; v < nv; v++)
        vidx[v] = seen[v] ? M++ : m; /* the untracked share the dummy bit m */
    free(seen);
    W = (m + 15) / 8;
    size_t sz = (NRA + 1) * W;
    /* pred was a dense nb x nb table; the CFG is sparse, so count the
     * edges, fill one flat list (bidx comes from ra_build), dedup the rows. */
    int *poff = xmalloc((size_t)(nb + 1) * sizeof *poff);
    int *npred = xcalloc((size_t)(nb ? nb : 1), sizeof *npred);
    int *fc = xcalloc((size_t)(nb ? nb : 1), sizeof *fc);
    for (int k = 0; k < nb; k++) { /* the edges, and the fallthrough rule */
        MInst *last = NULL;
        for (MInst *i = bl[k]->first; i; i = i->next) {
            last = i;
            for (int x = 0; x < i->n_op; x++)
                if (i->o[x].kind == MO_BLOCK)
                    npred[i->o[x].blk->bidx]++;
        }
        if (k + 1 < nb && last && !ends_branch(last->op))
            npred[k + 1]++;
    }
    poff[0] = 0;
    for (int k = 1; k <= nb; k++)
        poff[k] = poff[k - 1] + npred[k - 1];
    int *pflat = xmalloc((size_t)(poff[nb] ? poff[nb] : 1) * sizeof *pflat);
    for (int k = 0; k < nb; k++)
        for (MInst *i = bl[k]->first; i; i = i->next)
            for (int x = 0; x < i->n_op; x++)
                if (i->o[x].kind == MO_BLOCK)
                    pflat[poff[i->o[x].blk->bidx] + fc[i->o[x].blk->bidx]++] = k;
    for (int k = 0; k + 1 < nb; k++) { /* the fallthrough rule */
        MInst *last = NULL;
        for (MInst *i = bl[k]->first; i; i = i->next)
            last = i;
        if (last && !ends_branch(last->op))
            pflat[poff[k + 1] + fc[k + 1]++] = k;
    }
    for (int k = 0; k < nb; k++) { /* dedup the row, keeping its order */
        int w = 0;
        for (int x = 0; x < npred[k]; x++) {
            int v = pflat[poff[k] + x], dup = 0;
            for (int y = 0; y < w; y++)
                if (pflat[poff[k] + y] == v)
                    dup = 1;
            if (!dup)
                pflat[poff[k] + w++] = v;
        }
        npred[k] = w;
    }
    /* the transfer scratch and the meet accumulator live within one
     * block, so one each is enough (three nb x sz arrays were 1.26 GB). */
    unsigned char **st = xmalloc((size_t)nb * sizeof *st);
    for (int k = 0; k < nb; k++)
        st[k] = xmalloc(sz);
    unsigned char *ps = xmalloc(sz), *nxt = xmalloc(sz);
    memset(st[0], 0, sz);
    for (int k = 1; k < nb; k++)
        memset(st[k], 0xff, sz);
    for (;;) { /* from top the state only shrinks: this terminates */
        int changed = 0;
        for (int k = 0; k < nb; k++) {
            if (k) {
                memset(nxt, 0xff, sz);
                for (int x = 0; x < npred[k]; x++) {
                    int p = pflat[poff[k] + x]; /* the output of predecessor p, over its own state */
                    memcpy(ps, st[p], sz);
                    for (MInst *i = bl[p]->first; i; i = i->next)
                        do_inst(f, i, p, 0, ps, 0);
                    for (size_t y = 0; y < sz; y++)
                        nxt[y] &= ps[y];
                }
            } else
                memset(nxt, 0, sz);
            if (memcmp(nxt, st[k], sz)) {
                memcpy(st[k], nxt, sz);
                changed = 1;
            }
        }
        if (!changed)
            break;
    }
    /* the converged entry states; this walk reports the first failure */
    int k = 0;
    for (MBlock *b = f->first; b; b = b->next, k++) {
        int ii = 0;
        for (MInst *i = b->first; i; i = i->next, ii++) {
            do_inst(f, i, k, ii, st[k], 1);
        }
    }
    /* the arrays are this function's own: free them (the checker ran
     * over every function of a program and nothing was freed) */
    for (k = 0; k < nb; k++)
        free(st[k]);
    free(st), free(ps), free(nxt);
    free(bl), free(poff), free(npred), free(fc), free(pflat);
    free(vidx);
    vidx = NULL;
}
