/* opt.c: the IR passes and their driver, the IR's control flow (successors, preds,
 * rpo, dominators, the dominator tree, the dominance frontiers) and the verifier. */
#include "b32cc.h"
#include <stdlib.h>
#include <string.h>
#include <time.h> /* clock() for the B32CC_TIME pass timings */

int opt_no_verify = 1; /* the IR verifier is a debug check (--verify turns it on) */
int opt_level = 1; /* -O1 is the default: it runs the IR passes; -O0 is the switch that turns them off */
int opt_limit = -1; /* --opt-limit=N: only the first N functions; -1: all */
const char *opt_skip; /* --skip=LIST: the -O1 passes that don't run */

/* The -O1 passes. */
typedef void (*OptPass)(IrFunc *);
static void licm_pass(IrFunc *f); /* below */
static void latchdec_pass(IrFunc *f); /* below */
static void loopend_pass(IrFunc *f); /* below */
static void unroll_pass(IrFunc *f); /* below */
int opt_unroll = 2; /* --unroll=N, the factor small counted loops unroll by; 0: none */
static int licm_doms(Block *s, Block *b); /* below */
static void licm_insert_before_end(Block *b, IrInst *i); /* below */
static void sink_pass(IrFunc *f); /* below */
static void thread_pass(IrFunc *f); /* below */
static void offold_pass(IrFunc *f); /* below */
const char *const opt_pass_names[] = {"unreach", "mem2reg", "fold", "copy", "dce", "licm", "latchdec",
                                       "loopend", "unroll", "unssa", "offold", "sink", "thread",
                                       "inline", 0};
static const OptPass opt_passes[] = {ssa_unreach, ssa_mem2reg, fold_pass, copy_pass, dce_pass, licm_pass,
                                     latchdec_pass, loopend_pass, unroll_pass, ssa_unssa, offold_pass,
                                     sink_pass, thread_pass, 0};

int opt_pass(const char *name) {
    for (int i = 0; opt_pass_names[i]; i++)
        if (!strcmp(opt_pass_names[i], name))
            return i;
    return -1;
}

static int opt_skipped(int p) { /* pass p is in --skip=LIST? main.c checked the names */
    if (!opt_skip)
        return 0;
    const char *n = opt_pass_names[p];
    size_t len = strlen(n);
    for (const char *s = opt_skip; *s;) { /* the next comma-separated name (the old
         * s += strlen(s)+1 stepped over NULs, but main.c splits on commas, so only the first
         * name was ever seen and the walk ran off the end of the string) */
        size_t l = strcspn(s, ",");
        if (l == len && !strncmp(s, n, len))
            return 1;
        s += l + (*s == ',');
    }
    return 0;
}

/* Cooper, Harvey and Kennedy (2001), the doc's step 3: the first block on the way up from
 * x and y that both share, by their rpo numbers. */
static long isect_steps; /* idom walks in intersect, for B32CC_TIME */
static int rpo_desc(const void *a, const void *b) { /* deepest pred first */
    const Block *x = *(Block *const *)a, *y = *(Block *const *)b;
    return (y->rpo > x->rpo) - (y->rpo < x->rpo);
}
static Block *intersect(Block *x, Block *y) {
    while (x != y) {
        while (x->rpo > y->rpo)
            { x = x->idom; isect_steps++; }
        while (y->rpo > x->rpo)
            { y = y->idom; isect_steps++; }
    }
    return x;
}

static int in_list(Block **v, int n, Block *b) {
    for (int i = 0; i < n; i++)
        if (v[i] == b)
            return 1;
    return 0;
}

/* the `while (count--)` loops. The condition block computes dec = count - step (the
 * back-edge value) and branches on count itself, so count and dec are two live registers at
 * the latch and the back edge copies one into the other's. The decrement belongs on the edge
 * that loops: branch on count, then compute dec in a block on the true side, where count's
 * last use is that sub -- then both can share one register and the copy goes away.
 * Sound when every read of dec is dominated by the branch's true target: the exit path then
 * never runs the decrement, and nothing there can see it (a variable read after the loop
 * reads dec, so such functions keep the old form). */
static int dominated_by(Block *x, Block *d) { /* x == d counts (the idom walk ends at d) */
    while (x && x != x->idom) {
        if (x == d)
            return 1;
        x = x->idom;
    }
    return x == d;
}

static void latchdec_pass(IrFunc *f) {
    for (Block *b = f->blocks; b; b = b->next) {
        IrInst *term = b->last;
        if (!term || term->op != IR_BR)
            continue;
        int v = term->a; /* IR_BR: a is the condition */
        Block *t = term->target, *fall = term->target2;
        if (v < 0 || !t || !fall || t == b || t == fall)
            continue;
        IrInst *sub = NULL;
        for (IrInst *i = b->first; i && i != term; i = i->next)
            if (i->op == IR_SUB && i->a == v && i->d != v) {
                sub = i;
                break;
            }
        if (!sub)
            continue;
        int dec = sub->d;
        int ok = 1;
        /* dec is not read in b itself (before the branch it would lose its definition) */
        for (IrInst *i = b->first; i && i != term && ok; i = i->next) {
            int w[2], nw, nr;
            int *r = xmalloc((size_t)(i->nargs + 2) * sizeof *r); /* IR_CALL reads its args */
            ir_inst_regs(i, w, &nw, r, &nr);
            if (i == sub) {
                free(r);
                continue;
            }
            if (i->op == IR_PHI) {
                /* the back-edge phi stays in b: its dec inputs come from the true side,
                 * where L (and so dec) dominates the predecessor */
                for (int k = 0; k < i->nargs && ok; k++)
                    if (i->args[k] == dec && !dominated_by(i->from[k], t))
                        ok = 0;
                free(r);
                continue;
            }
            for (int k = 0; k < nw; k++)
                if (w[k] == dec)
                    ok = 0;
            for (int k = 0; k < nr; k++)
                if (r[k] == dec)
                    ok = 0;
            free(r);
        }
        /* every other read of dec, and every phi fed with it, is on the true side */
        for (Block *y = f->blocks; y && ok; y = y->next) {
            if (y == b)
                continue;
            for (IrInst *i = y->first; i && ok; i = i->next) {
                if (i->op == IR_PHI) {
                    /* a phi fed with dec: from block b only into t (the edge is rewritten);
                     * from anywhere else, dec must dominate that predecessor */
                    for (int k = 0; k < i->nargs && ok; k++)
                        if (i->args[k] == dec) {
                            Block *p = i->from[k];
                            ok = p == b ? y == t : dominated_by(p, t);
                        }
                } else {
                    int w[2], nw, nr;
                    int *r = xmalloc((size_t)(i->nargs + 2) * sizeof *r);
                    ir_inst_regs(i, w, &nw, r, &nr);
                    for (int k = 0; k < nr; k++)
                        if (r[k] == dec && !dominated_by(y, t))
                            ok = 0;
                    free(r);
                }
            }
        }
        if (!ok)
            continue;
        /* rewrite: branch to a new block L holding the sub, then on to t */
        Block *L = ir_new_block(f);
        IrInst *ni = ir_emit(L, IR_SUB);
        ni->d = dec;
        ni->a = v;
        ni->b = sub->b;
        IrInst *nj = ir_emit(L, IR_JMP);
        nj->target = t;
        term->target = L;
        /* place L just before t in the block list: its jump then falls through into t,
         * and isel drops the fall-through jump, so the edge costs one sub, not two */
        if (t != f->blocks) { /* not before the entry: ir_cfg takes f->blocks as the entry */
            Block *q = NULL;
            for (Block *z = f->blocks; z; q = z, z = z->next)
                if (z == L)
                    break;
            if (q) {
                q->next = L->next;
                f->last_block = q; /* L was the tail; after the move q is, or ir_new_block splices into the list */
            } else
                f->blocks = L->next;
            q = NULL;
            for (Block *z = f->blocks; z; q = z, z = z->next)
                if (z == t)
                    break;
            if (q) {
                L->next = q->next;
                q->next = L;
            } else {
                L->next = f->blocks;
                f->blocks = L;
            }
        }
        IrInst *prev = NULL;
        for (IrInst *i = b->first; i && i != term; prev = i, i = i->next)
            if (i == sub)
                break;
        if (prev)
            prev->next = sub->next;
        else
            b->first = sub->next;
        f->cfg_ok = 0; /* the CFG changed; the ir_cfg below recomputes the dominators */
        ir_cfg(f);
        /* phis of t fed from b: the edge into t is now from L */
        for (IrInst *i = t->first; i; i = i->next)
            if (i->op == IR_PHI)
                for (int k = 0; k < i->nargs; k++)
                    if (i->from[k] == b)
                        i->from[k] = L;
    }
}

/* a counted loop tests its pointer, not its count. After latchdec a `while (count--)`
 * loop's header holds phis; the count phi is [P vinit][B dec] with dec = count - 1 in a block
 * on the branch's true side, and the branch tests the count itself (or, in a do-loop, a test
 * block whose only pred is the header does). The count is used only for that test. When a
 * second phi walks a value by a constant step on every entry (a pointer advancing through an
 * object), the loop can test that pointer against an end computed once before the loop:
 * end = yinit + vinit * K (the trip count is vinit -- the count reaches 0 at that visit --
 * and the walker is that far along). The count's phi, its decrement and its register go;
 * the test is `pointer ne end`. An int walker (one no load or store addresses) could wrap,
 * so the walker must be a load's or store's address; a count read anywhere but the test
 * keeps the old form. */
static IrInst *le_def(const IrFunc *f, int v) { /* the one def of vreg v, or NULL */
    IrInst *found = NULL;
    for (Block *b = f->blocks; b; b = b->next)
        for (IrInst *i = b->first; i; i = i->next)
            if (i->d == v || i->d2 == v) {
                if (found)
                    return NULL;
                found = i;
            }
    return found;
}

static int le_const(const IrFunc *f, int r, int64_t *out) { /* r is const K, K != 0, an int */
    IrInst *d = le_def(f, r);
    if (!d || d->op != IR_CONST)
        return 0;
    *out = d->imm;
    return *out != 0 && *out >= -2147483648LL && *out <= 2147483647LL;
}

static IrInst *le_new(IrOp op) { /* a fresh, unlinked instruction, as ssa.c's inst_prepend */
    IrInst *i = xcalloc(1, sizeof *i);
    i->op = op;
    i->d = i->a = i->b = i->d2 = -1;
    return i;
}

static void loopend_pass(IrFunc *f) {
    if (f->nreach < 2)
        return;
    for (Block *h = f->blocks; h; h = h->next) {
        if (h->npreds != 2 || h->preds[0] == h->preds[1])
            continue;
        Block *P = h->preds[0], *B = h->preds[1];
        if (!P->last || P->last->op != IR_JMP || P->last->target != h || !licm_doms(P, h)) {
            Block *t = P;
            P = B;
            B = t; /* the preheader is the pred that is not inside the loop */
            if (!licm_doms(P, h) || !P->last || P->last->op != IR_JMP || P->last->target != h)
                continue;
        }
        /* the count phi: [P vinit][B dec], dec = count sub const 1 */
        IrInst *pcnt = NULL, *sub = NULL, *ystep = NULL;
        int v = -1, vinit = -1, yinit = -1, ystepv = -1, py = -1;
        for (IrInst *i = h->first; i && !pcnt; i = i->next) {
            if (i->op != IR_PHI || i->nargs != 2)
                continue;
            for (int k = 0; k < 2; k++) {
                if (i->from[k] != B)
                    continue;
                IrInst *d = le_def(f, i->args[k]);
                int64_t one;
                if (d && d->op == IR_SUB && d->a == i->d && le_const(f, d->b, &one) && one == 1) {
                    pcnt = i;
                    sub = d;
                    v = i->d;
                    vinit = i->args[1 - k];
                }
            }
        }
        if (!pcnt)
            continue;
        /* A count that starts from a shift or a mask (`total >> 2`, `total & 3`: the tail of
         * a split, calloc's last two loops) runs a handful of times at most, so the end the
         * preheader computes costs more instructions than the subs it removes; those loops
         * are left alone. A loop counted by a length or a span runs as many times as the
         * count says, and the setup pays for itself. */
        if (vinit != v) {
            int cur = vinit;
            IrInst *vd;
            for (int hop = 0; hop < 4; hop++) {
                vd = le_def(f, cur);
                if (!vd || (vd->op != IR_AND && vd->op != IR_SHL && vd->op != IR_SHR &&
                            vd->op != IR_SAR && vd->op != IR_PHI))
                    break;
                if (vd->op != IR_PHI || vd->nargs != 2)
                    break; /* a shift or a mask: the count is a remainder */
                Block *hb = NULL; /* the phi's own header: the arg from the block the header
                                   * does not dominate is the value entering the earlier loop */
                for (Block *y = f->blocks; y && !hb; y = y->next)
                    for (IrInst *i = y->first; i && !hb; i = i->next)
                        if (i == vd)
                            hb = y;
                int k = -1;
                if (hb) {
                    int d0 = licm_doms(hb, vd->from[0]), d1 = licm_doms(hb, vd->from[1]);
                    if (d0 && !d1)
                        k = 1;
                    else if (d1 && !d0)
                        k = 0;
                }
                if (k < 0)
                    break;
                cur = vd->args[k];
            }
            if (vd && (vd->op == IR_AND || vd->op == IR_SHL || vd->op == IR_SHR || vd->op == IR_SAR))
                continue;
        }
        /* the walker phi: [P yinit][B ystep], ystep = walker + const K. The first phi
         * that walks by a constant wins; another phi (a position advanced by a variable
         * step, say) is no walker and must not veto the phi that is. */
        int64_t K = 0;
        for (IrInst *i = h->first; i && !ystep; i = i->next) {
            if (i == pcnt || i->op != IR_PHI || i->nargs != 2 || i->d == v)
                continue;
            int k = i->from[0] == B ? 0 : (i->from[1] == B ? 1 : -1);
            if (k < 0 || i->from[1 - k] != P)
                continue;
            IrInst *d = le_def(f, i->args[k]);
            int kr = d && d->op == IR_ADD ? (d->a == i->d ? d->b : d->a) : -1;
            if (kr < 0 || ((d->a == i->d) == (d->b == i->d)) || !le_const(f, kr, &K))
                continue;
            ystep = d;
            yinit = i->args[1 - k];
            py = i->d;
            ystepv = i->args[k];
        }
        if (!ystep)
            continue; /* the walker only advances: walker + K, K a constant */
        /* the count is read only by the sub and by one branch */
        IrInst *br = NULL;
        Block *tbr = NULL;
        int ok = 1;
        for (Block *y = f->blocks; y && ok; y = y->next) {
            for (IrInst *i = y->first; i && ok; i = i->next) {
                if (i == sub)
                    continue;
                if (i == pcnt) /* the count phi carries the decrement's result as its
                     * backedge argument: not a read of it after the loop */
                    continue;
                if (i->op == IR_BR && i->a == v) {
                    if (br)
                        ok = 0;
                    else {
                        br = i;
                        tbr = y;
                    }
                    continue;
                }
                int w[2], nw, nr;
                int *r = xmalloc((size_t)(i->nargs + 2) * sizeof *r);
                ir_inst_regs(i, w, &nw, r, &nr);
                for (int k = 0; k < nr; k++)
                    if (r[k] == v || r[k] == sub->d) /* the decrement's result is the
                             * count's value on the exit edge: a read of it after the loop
                             * would dangle once the sub goes */
                        ok = 0;
                free(r);
            }
        }
        if (!ok || !br)
            continue;
        if (tbr != h && (tbr->npreds != 1 || tbr->preds[0] != h))
            continue; /* the test runs at most once per visit to the header */
        /* the walker is a pointer: a load or store addresses it or its step */
        ok = 0;
        for (Block *y = f->blocks; y && !ok; y = y->next)
            for (IrInst *i = y->first; i && !ok; i = i->next)
                if ((i->op == IR_LOAD || i->op == IR_STORE) && (i->a == py || i->a == ystepv))
                    ok = 1;
        if (!ok)
            continue;
        /* rewrite: end = yinit + vinit * K at the end of P; cn = py ne end before the branch */
        int end = ir_new_vreg(f);
        if (K == 1) {
            IrInst *ie = le_new(IR_ADD);
            licm_insert_before_end(P, ie);
            ie->d = end;
            ie->a = yinit;
            ie->b = vinit;
        } else { /* end = yinit + vinit * K */
            int kc = ir_new_vreg(f), tmp = ir_new_vreg(f);
            IrInst *ic = le_new(IR_CONST);
            licm_insert_before_end(P, ic);
            ic->d = kc;
            ic->imm = K;
            IrInst *im = le_new(IR_MUL);
            licm_insert_before_end(P, im);
            im->d = tmp;
            im->a = vinit;
            im->b = kc;
            IrInst *ia = le_new(IR_ADD);
            licm_insert_before_end(P, ia);
            ia->d = end;
            ia->a = yinit;
            ia->b = tmp;
        }
        /* the test reads the walker's NEXT value (the add's result) against
         * end + K when the add sits in the header or the test block -- it
         * dominates the test there -- so the walker updates in place and the
         * loop needs no copy at the top; an add anywhere else (a latch, a
         * body block after the test) is not computed yet at the first visit */
        Block *yb = NULL;
        for (Block *y = f->blocks; y && !yb; y = y->next)
            for (IrInst *i = y->first; i && !yb; i = i->next)
                if (i == ystep)
                    yb = y;
        int end2 = -1;
        if (yb == h || yb == tbr) {
            end2 = ir_new_vreg(f);
            int k2 = ir_new_vreg(f);
            IrInst *ic2 = le_new(IR_CONST);
            licm_insert_before_end(P, ic2);
            ic2->d = k2;
            ic2->imm = K;
            IrInst *ia2 = le_new(IR_ADD);
            licm_insert_before_end(P, ia2);
            ia2->d = end2;
            ia2->a = end;
            ia2->b = k2;
        }
        int cn = ir_new_vreg(f);
        IrInst *icn = le_new(IR_NE);
        licm_insert_before_end(tbr, icn);
        icn->d = cn;
        icn->a = end2 >= 0 ? ystepv : py;
        icn->b = end2 >= 0 ? end2 : end;
        br->a = cn;
        /* the count's sub and phi go; dce_pass takes the const with them */
        for (Block *y = f->blocks; y; y = y->next)
            for (IrInst *i = y->first, *prev = NULL; i; prev = i, i = i->next)
                if (i == sub) {
                    if (prev)
                        prev->next = i->next;
                    else
                        y->first = i->next;
                    break;
                }
        IrInst *prev = NULL;
        for (IrInst *i = h->first; i; prev = i, i = i->next)
            if (i == pcnt)
                break;
        if (prev)
            prev->next = pcnt->next;
        else
            h->first = pcnt->next;
        if (ir_trace)
            fprintf(stderr, "  loopend %s: L%d tests the pointer, not the count\n", f->name, h->id);
        dce_pass(f);
    }
}

/* unroll the small counted loops loopend left. The shape is the one loopend builds
 * (or a pointer loop that already has it):
 *   P:  ...; JMP h                    the preheader
 *   h:  phis [P init][B back]; cn = walker NE end; br cn TT / exit
 *   TT: JMP B                         (TT may be B itself)
 *   B:  the body; walker add (y + K), K a constant; JMP h
 * The loop becomes a main loop of U copies (H the new header, T the copies) plus the
 * original loop as the remainder. H guards with "at least U trips left": g = y + (U-1)K and
 * g <u end (K > 0, or the negation for K < 0) holds exactly when the trip count is >= U, so a
 * short trip falls through to the remainder after one extra compare. Copy c of the body uses
 * w_c = y + cK for the walker (copy 0 uses y itself), so the walker needs one add per body
 * (ynext = y + U K) and offold folds the rest into the load offsets. Every other carried
 * value chains through the copies: copy c reads copy c-1's back value. Skipped: calls and
 * runtime helpers in the body, more than UNROLL_MAX insts in it, the test or the walker's add
 * elsewhere than the shape above, a phi's back value not defined in B, or a read of a non-phi
 * def of h (the copies run before h's other insts would). --unroll=N picks U; 0: off. */
#define UNROLL_MAX 8

static IrInst *un_def_in(Block *b, int v) { /* the inst of block b defining v, or NULL */
    for (IrInst *i = b->first; i; i = i->next)
        if (i->d == v || i->d2 == v)
            return i;
    return NULL;
}

static void un_append(Block *b, IrInst *i) { /* append i to b */
    i->next = NULL;
    if (!b->first) {
        b->first = b->last = i;
        return;
    }
    b->last->next = i;
    b->last = i;
}

static int un_bad(IrOp op) { /* not safe to copy into the unrolled body */
    return op == IR_CALL || op == IR_CALLI || op == IR_MEMCPY || op == IR_ZERO ||
           op == IR_VASTART || op == IR_GETSP || op == IR_SETSP;
}

static void unroll_pass(IrFunc *f) {
    if (opt_unroll != 2 && opt_unroll != 4)
        return;
    for (Block *h = f->blocks; h; h = h->next) {
        if (h->npreds != 2 || h->preds[0] == h->preds[1])
            continue;
        Block *P = h->preds[0], *B = h->preds[1];
        if (!licm_doms(P, h) || !P->last || P->last->op != IR_JMP || P->last->target != h) {
            Block *t = P;
            P = B;
            B = t; /* the preheader is the pred that is not inside the loop */
            if (!licm_doms(P, h) || !P->last || P->last->op != IR_JMP || P->last->target != h)
                continue;
        }
        if (B == h || !B->last || B->last->op != IR_JMP || B->last->target != h)
            continue;
        IrInst *br = h->last;
        if (!br || br->op != IR_BR || br->target == h || br->target2 == h)
            continue;
        Block *TT = br->target;
        if (TT == h)
            continue;
        if (TT != B) {
            if (!TT->last || TT->last->op != IR_JMP || TT->last->target != B)
                continue;
            if (TT->npreds != 1 || TT->preds[0] != h)
                continue;
        }
        if (B->npreds != 1 || B->preds[0] != (TT == B ? h : TT))
            continue;
        /* the walker: a phi of h whose back value in B is y + K, K a constant */
        IrInst *pw = NULL, *wadd = NULL;
        int64_t K = 0;
        int py = -1;
        for (IrInst *i = h->first; i && i != br; i = i->next) {
            if (i->op != IR_PHI || i->nargs != 2)
                continue;
            int k = i->from[0] == B ? 0 : (i->from[1] == B ? 1 : -1);
            if (k < 0 || i->from[1 - k] != P)
                continue;
            IrInst *d = un_def_in(B, i->args[k]);
            if (!d && TT != B)
                d = un_def_in(TT, i->args[k]);
            if (!d || d->op != IR_ADD || (d->a == i->d) == (d->b == i->d))
                continue;
            int other = d->a == i->d ? d->b : d->a;
            if (!le_const(f, other, &K))
                continue;
            pw = i;
            wadd = d;
            py = i->d;
            break;
        }
        if (!pw)
            continue;
        /* the test: cn = walker OP end in h (NE, or a counted <, <= with the walker on the
         * left and K > 0), end defined outside the loop */
        IrInst *cn = NULL;
        for (IrInst *i = h->first; i && i != br; i = i->next)
            if (i->d == br->a && (i->op == IR_NE || i->op == IR_LTS || i->op == IR_LTU ||
                                  i->op == IR_LES || i->op == IR_LEU) &&
                (i->a == py || i->b == py) && (i->op == IR_NE || (i->a == py && K > 0))) {
                cn = i;
                break;
            }
        if (!cn)
            continue;
        int endv = cn->a == py ? cn->b : cn->a;
        if (endv == py || un_def_in(h, endv) || un_def_in(TT, endv) || un_def_in(B, endv))
            continue;
        /* every phi of h: two args from P and B, the back value defined in B */
        int nphi = 0;
        for (IrInst *i = h->first; i && i != br; i = i->next)
            if (i->op == IR_PHI)
                nphi++;
        if (!nphi)
            continue;
        IrInst **phis = xmalloc((size_t)nphi * sizeof *phis);
        int ok = 1, n = 0, wpi = -1;
        for (IrInst *i = h->first; i && i != br; i = i->next) {
            if (i->op != IR_PHI)
                continue;
            int k = i->from[0] == B ? 0 : (i->from[1] == B ? 1 : -1);
            IrInst *bd = k >= 0 ? un_def_in(B, i->args[k]) : NULL;
            if (!bd && k >= 0 && TT != B)
                bd = un_def_in(TT, i->args[k]);
            if (i->nargs != 2 || k < 0 || i->from[1 - k] != P || !bd) {
                ok = 0;
                break;
            }
            phis[n++] = i;
            if (i == pw)
                wpi = n - 1;
        }
        /* the body: no calls or runtime helpers, at most UNROLL_MAX insts, and no read of a
         * non-phi def of h or of TT (the copies run before those would) */
        int nbody = 0, nload = 0;
        for (IrInst *i = B->first; i && i != B->last && ok; i = i->next) {
            if (un_bad(i->op)) {
                ok = 0;
                break;
            }
            int w[2], nw, nr;
            int *r = xmalloc((size_t)(i->nargs + 2) * sizeof *r);
            ir_inst_regs(i, w, &nw, r, &nr);
            for (int k = 0; k < nr && ok; k++) {
                IrInst *d = un_def_in(h, r[k]);
                if (d && d->op != IR_PHI)
                    ok = 0;
                if (TT == B && un_def_in(TT, r[k]))
                    ok = 0; /* a read of an earlier body inst: the copies would dangle */
            }
            free(r);
            if (i->op == IR_LOAD)
                nload++;
            nbody++;
        }
        for (IrInst *i = TT != B ? TT->first : NULL; i && i != TT->last && ok; i = i->next) {
            if (un_bad(i->op))
                ok = 0;
            else {
                int w[2], nw, nr;
                int *r = xmalloc((size_t)(i->nargs + 2) * sizeof *r);
                ir_inst_regs(i, w, &nw, r, &nr);
                for (int k = 0; k < nr && ok; k++) {
                    IrInst *d = un_def_in(h, r[k]);
                    if (d && d->op != IR_PHI)
                        ok = 0;
                }
                free(r);
                if (i->op == IR_LOAD)
                    nload++;
            }
            nbody++;
        }
        /* the point is several independent loads for the scheduler: a body with one or none
         * only doubles the code to save a branch */
        if (!ok || nbody > UNROLL_MAX || nload < 1) {
            free(phis);
            continue;
        }
        int U = opt_unroll;
        if (U == 2 && nload >= 2) U = 4; /* by 4 where it pays: a load-rich body gives the
                                          * scheduler several loads per copy to place */
        if (TT != B) { /* the body starts in TT, which only jumps to B: splice TT's insts
                        * into B's front, point the test at B and drop TT from the list */
            IrInst *tl = TT->last;
            if (TT->first != tl) {
                IrInst *tend = TT->first;
                while (tend->next != tl)
                    tend = tend->next;
                tend->next = B->first;
                B->first = TT->first;
            }
            br->target = B;
            Block *bb = f->blocks;
            for (; bb && bb->next != TT; bb = bb->next)
                ;
            if (bb) {
                bb->next = TT->next;
                if (TT->next)
                    TT->next->prev = bb;
            }
            TT->first = TT->last = NULL; /* the insts moved to B; TT is orphaned */
            f->cfg_ok = 0; /* the CFG changed: rpo and preds must be recomputed */
        }
        /* H: the new header; T: the U copies. New vregs: one phi per carried value, the
         * walker's value per copy (wv[c]: the phi in copy 0, an add y + cK at T's head in
         * the middle copies, the guard's pointer g in the last, ynext after the body), the
         * consts c*K and the guard's compare; the consts live in H, which dominates T, so
         * the copies reuse them. */
        Block *H = ir_new_block(f), *T = ir_new_block(f);
        int *hphi = xmalloc((size_t)nphi * sizeof *hphi);
        IrInst **hinst = xmalloc((size_t)nphi * sizeof *hinst);
        int *wv = xmalloc((size_t)(U + 1) * sizeof *wv);
        int *ck = xmalloc((size_t)(U + 1) * sizeof *ck);
        for (int c = 1; c < U - 1; c++)
            wv[c] = ir_new_vreg(f); /* the adds at T's head */
        for (int c = 1; c <= U; c++)
            ck[c] = ir_new_vreg(f); /* the consts c*K, defined in H */
        int ynext = ir_new_vreg(f), g = ir_new_vreg(f), cfull = ir_new_vreg(f);
        for (int k = 0; k < nphi; k++)
            hphi[k] = ir_new_vreg(f);
        wv[0] = hphi[wpi];
        wv[U - 1] = g; /* the guard's pointer is the last copy's walker */
        wv[U] = ynext;
        for (int k = 0; k < nphi; k++) { /* H's phis, first in the block: the back value
                                          * comes from T, filled after the copies */
            IrInst *p = phis[k], *i = le_new(IR_PHI);
            int pk = p->from[0] == P ? 0 : 1;
            i->d = hphi[k];
            i->nargs = 2;
            i->from = xcalloc(2, sizeof *i->from);
            i->args = xcalloc(2, sizeof *i->args);
            i->from[0] = P;
            i->args[0] = p->args[pk];
            i->from[1] = T;
            i->args[1] = -1;
            hinst[k] = i;
            un_append(H, i);
        }
        for (int c = 1; c <= U; c++) {
            IrInst *ic = le_new(IR_CONST);
            ic->d = ck[c];
            ic->imm = (int64_t)c * K;
            un_append(H, ic);
        }
        IrInst *ig = le_new(IR_ADD); /* g = y + (U-1)K: the guard's pointer */
        ig->d = g;
        ig->a = hphi[wpi];
        ig->b = ck[U - 1];
        un_append(H, ig);
        /* full when at least U iterations remain: g <u end when K > 0, g >u end (LEU false)
         * when K < 0; g == end means U-1 remain, so it goes to the remainder loop either way */
        IrInst *ic2 = le_new(cn->op == IR_NE ? (K > 0 ? IR_LTU : IR_LEU) : cn->op);
        ic2->d = cfull;
        ic2->a = g;
        ic2->b = endv;
        un_append(H, ic2);
        IrInst *ibr = le_new(IR_BR);
        ibr->a = cfull;
        ibr->target = K > 0 ? T : h;
        ibr->target2 = K > 0 ? h : T;
        un_append(H, ibr);
        for (int c = 1; c < U - 1; c++) { /* T's head: the walkers of the middle copies */
            IrInst *iw = le_new(IR_ADD);
            iw->d = wv[c];
            iw->a = hphi[wpi];
            iw->b = ck[c];
            un_append(T, iw);
        }
        /* B's insts to copy, in order, without the terminator and the walker's add */
        int nb = 0;
        for (IrInst *i = B->first; i && i != B->last; i = i->next)
            if (i != wadd)
                nb++;
        IrInst **binst = xmalloc((size_t)nb * sizeof *binst);
        nb = 0;
        for (IrInst *i = B->first; i && i != B->last; i = i->next)
            if (i != wadd)
                binst[nb++] = i;
        /* prev[k]: copy c-1's back value for phi k. The copies chain through it: copy c
         * reads phi k's value from prev[k] (or H's phi in copy 0), and a read of the
         * walker's add's result maps to the next copy's walker wv[c+1]. */
        int *prev = xmalloc((size_t)nphi * sizeof *prev);
        for (int c = 0; c < U; c++) {
            int *defmap = xmalloc((size_t)f->nvregs * sizeof *defmap);
            for (int v = 0; v < f->nvregs; v++)
                defmap[v] = v;
            defmap[wadd->d] = wv[c + 1];
            for (int j = 0; j < nb; j++) {
                IrInst *i = binst[j], *ni = le_new(i->op);
                ni->d = i->d >= 0 ? ir_new_vreg(f) : -1;
                ni->size = i->size;
                ni->is_signed = i->is_signed;
                ni->is_volatile = i->is_volatile;
                ni->slot = i->slot;
                ni->imm = i->imm;
                ni->sym = i->sym;
                int ops[2] = {i->a, i->b};
                for (int q = 0; q < 2; q++) {
                    int r = ops[q];
                    if (r < 0)
                        continue;
                    if (r == py) {
                        r = wv[c];
                    } else {
                        int isphi = 0;
                        for (int k = 0; k < nphi; k++)
                            if (phis[k]->d == r) {
                                r = c == 0 ? hphi[k] : prev[k];
                                isphi = 1;
                                break;
                            }
                        if (!isphi)
                            r = defmap[r];
                    }
                    ops[q] = r;
                }
                ni->a = ops[0];
                ni->b = ops[1];
                un_append(T, ni);
                if (i->d >= 0)
                    defmap[i->d] = ni->d;
            }
            for (int k = 0; k < nphi; k++) { /* this copy's back value per phi */
                IrInst *p = phis[k];
                int bk = p->from[0] == B ? 0 : 1;
                prev[k] = p == pw ? wv[c + 1] : defmap[un_def_in(B, p->args[bk])->d];
            }
            free(defmap);
        }
        for (int k = 0; k < nphi; k++)
            hinst[k]->args[1] = prev[k]; /* the last copy's back values */
        IrInst *iy = le_new(IR_ADD); /* ynext = y + U K: the one walker add per body */
        iy->d = ynext;
        iy->a = hphi[wpi];
        iy->b = ck[U];
        un_append(T, iy);
        IrInst *ij = le_new(IR_JMP); /* T is the unrolled loop's back edge: it jumps to H */
        ij->target = H;
        un_append(T, ij);
        P->last->target = H; /* the preheader now enters at H */
        f->cfg_ok = 0;
        ir_cfg(f);
        /* the old loop is the remainder: h's phis take their front value from H now. The
         * phi args follow the order of preds[] by index, and ir_cfg fills preds in block
         * list order: h's preds are now [B, H] (B jumps to h, H branches to h) */
        for (int k = 0; k < nphi; k++) {
            IrInst *p = phis[k];
            int back = p->args[p->from[0] == B ? 0 : 1]; /* the back value, before from[] moves */
            for (int j = 0; j < h->npreds; j++) {
                p->from[j] = h->preds[j];
                p->args[j] = h->preds[j] == H ? hphi[k] : back;
            }
        }
        if (ir_trace)
            fprintf(stderr, "  unroll %s: L%d by %d\n", f->name, h->id, U);
        free(phis);
        free(hinst);
        free(hphi);
        free(wv);
        free(ck);
        free(binst);
        free(prev);
        f->cfg_ok = 0;
        ir_cfg(f);
    }
}
static void push_block(Block ***arr, int *n, int *cap, Block *b) { /* geometric growth; by one meant a realloc per push */
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 8;
        *arr = realloc(*arr, (size_t)*cap * sizeof **arr);
        if (!*arr)
            fatal("out of memory");
    }
    (*arr)[(*n)++] = b;
}

void ir_cfg(IrFunc *f) {
    if (f->cfg_ok) /* nothing changed since the last run; the fields still hold */
        return;
    int tm = getenv("B32CC_TIME") != NULL; /* per-section times */
    double t0 = tm ? (double)clock() / CLOCKS_PER_SEC : 0, t1;
#define TIC(what) if (tm) { t1 = (double)clock() / CLOCKS_PER_SEC; \
        fprintf(stderr, "[cfg] %s %.2f\n", what, t1 - t0); t0 = t1; }
    /* reset the fields, and the successors from each block's terminator */
    int n = 0;
    for (Block *b = f->blocks; b; b = b->next, n++) {
        b->nsuccs = 0;
        b->rpo = -1;
        b->idom = NULL;
        b->npreds = 0; /* the arrays are kept (their capacity too) */
        b->nkids = 0;
        b->ndf = 0;
        IrInst *t = b->last;
        if (t && t->op == IR_JMP)
            b->succs[b->nsuccs++] = t->target;
        else if (t && t->op == IR_BR) {
            b->succs[b->nsuccs++] = t->target;
            if (t->target2 != t->target)
                b->succs[b->nsuccs++] = t->target2; /* one successor when both are the same block */
        }
    }
    f->nreach = 0;
    TIC("succs");
    if (n == 0)
        return;

    /* the rpo: a depth-first walk from the entry, successors in order, the blocks numbered
     * in postorder, iteratively (a function can have thousands of blocks). A visited stamp:
     * a block is pushed once, else a finished subtree would be re-entered (exponential). */
    Block *entry = f->blocks;
    /* the scratch buffers are reused across calls -- ir_cfg runs up to
     * 14 times per function under -O1 and each buffer is only live inside one
     * call; next_succ[i] is only read after stack[i] was written this call */
    static Block **stack, **postblk;
    static int *next_succ;
    static int cap;
    if (cap < n) {
        free(stack);
        free(postblk);
        free(next_succ);
        stack = xmalloc((size_t)n * sizeof *stack);
        postblk = xmalloc((size_t)n * sizeof *postblk);
        next_succ = xmalloc((size_t)n * sizeof *next_succ);
        cap = n;
    }
    static int stamp;
    int top = 0, nr = 0;
    entry->cfg_seen = ++stamp;
    next_succ[0] = 0; /* the reused buffer: the entry's counter starts again */
    stack[top++] = entry;
    for (;;) {
        int i = top - 1;
        Block *b = stack[i];
        if (next_succ[i] < b->nsuccs) {
            Block *s = b->succs[next_succ[i]++];
            if (s->cfg_seen != stamp) {
                s->cfg_seen = stamp;
                next_succ[top] = 0; /* the slot may be reused: the counter starts again */
                stack[top++] = s;
            }
        } else {
            postblk[nr++] = b; /* each block is pushed once, so it ends up here once */
            if (--top == 0)
                break;
        }
    }
    f->nreach = nr;
    if (f->rcap < nr) { /* keep the buffer across calls */
        f->rcap = nr;
        f->rpo_order = xmalloc((size_t)nr * sizeof *f->rpo_order);
    }
    for (int i = 0; i < nr; i++) {
        postblk[i]->rpo = nr - 1 - i; /* the entry is 0; the unreachable stay -1 */
        f->rpo_order[postblk[i]->rpo] = postblk[i];
    }
    TIC("dfs+rpo");

    /* the preds: each reachable block, walked in list order, is appended to its successors' preds */
    for (Block *b = f->blocks; b; b = b->next) {
        if (b->rpo < 0)
            continue;
        for (int i = 0; i < b->nsuccs; i++)
            push_block(&b->succs[i]->preds, &b->succs[i]->npreds, &b->succs[i]->pcap, b);
    }
    TIC("preds");
    /* order each block's preds deepest-first. The dominator fold below is
     * order-independent (LCA is associative), but its cost is not: with the
     * shallowest preds first the accumulator hits the root after one intersect
     * and every later intersect walks the whole idom chain -- 4.3e9 steps on a
     * 65536-pred fan-in whose preds form a chain. The sorted copy goes to psort,
     * not preds[]: phi args are coupled to preds[] by index (opt.c:732), and
     * reordering preds[] would break them. rpo numbers are
     * distinct, so the sorted order is deterministic. */
    for (int i = 0; i < nr; i++) {
        Block *b = f->rpo_order[i];
        if (b->npreds > 1) {
            if (b->spcap < b->npreds) {
                b->spcap = b->npreds * 2;
                b->psort = realloc(b->psort, (size_t)b->spcap * sizeof *b->psort);
                if (!b->psort)
                    fatal("out of memory");
            }
            memcpy(b->psort, b->preds, (size_t)b->npreds * sizeof *b->psort);
            qsort(b->psort, (size_t)b->npreds, sizeof *b->psort, rpo_desc);
        }
    }
    TIC("sort");

    /* the dominators, the doc's steps 1-4 (Cooper-Harvey-Kennedy), the blocks in the rpo order
     * ascending. The fixpoint is the same either way -- the order only changes how fast it is
     * reached: descending (postorder) made a chain of case blocks converge one sweep per case
     * (2003 sweeps for 2000 cases); ascending takes a couple. */
    entry->idom = entry;
    long nsweep = 0, nstep = 0;
    for (;;) {
        int changed = 0;
        nsweep++;
        for (int i = 1; i < nr; i++) {
            Block *b = f->rpo_order[i];
            Block **pl = b->npreds > 1 ? b->psort : b->preds; /* deepest first */
            Block *nw = NULL;
            for (int k = 0; k < b->npreds; k++) {
                Block *p = pl[k];
                if (p->idom && (!nw || p->rpo > nw->rpo))
                    nw = p; /* seed: the deepest pred (any pred works for an LCA fold;
                             * the deep one keeps the walks short -- see the fold) */
            }
            if (!nw)
                continue;
            for (int k = 0; k < b->npreds; k++) {
                Block *p = pl[k];
                if (p != nw && p->idom) {
                    nw = intersect(p, nw); /* idom(b) is the LCA of b's PREDS (the
                             * textbook formula), folded deepest-first. The old code folded
                             * intersect(p->idom, acc) seeded with the shallowest pred: the
                             * acc sat at that shallow block and every intersect walked its
                             * whole chain down to it -- 4.3e9 steps (~12 s) for a 65536-pred
                             * fan-in in a chain. Folding the preds deepest-first, each
                             * intersect walks one step along the chain instead. */
                    nstep++;
                }
            }
            if (b->idom != nw) {
                b->idom = nw;
                changed = 1;
            }
        }
        if (!changed)
            break;
    }
    entry->idom = NULL;
    if (tm)
        fprintf(stderr, "[idom] sweeps %ld interects %ld steps %ld\n", nsweep, nstep, isect_steps);
    TIC("idom");

    /* the dominator tree: each reachable block other than the entry goes to its idom's kids, in the rpo order */
    for (int i = 1; i < nr; i++) {
        Block *b = f->rpo_order[i];
        push_block(&b->idom->kids, &b->idom->nkids, &b->idom->kcap, b);
    }
    TIC("kids");

    /* the dominance frontiers, the doc's last step */
    for (int i = 0; i < nr; i++) {
        Block *b = f->rpo_order[i];
        if (b->npreds < 2)
            continue;
        for (int k = 0; k < b->npreds; k++) {
            Block *r = b->preds[k];
            while (r && r != b->idom) { /* for the entry, b->idom is NULL: the walk ends after it */
                if (in_list(r->df, r->ndf, b))
                    break; /* b is already in r's df, so the walk that put it there
                              covered every idom ancestor of r up to idom(b) too: stop.
                              The full walk cost O(depth) per pred -- O(n^2) for a block
                              with n preds (a 65536-term && chain: 2.1G steps). */
                push_block(&r->df, &r->ndf, &r->dcap, b);
                r = r->idom;
            }
        }
    }
    TIC("df");
    f->cfg_ok = 1; /* the fields above match the blocks until a pass changes them */
}

/* jump threading. A jump to a block that begins with a jump becomes a jump to that
 * jump's target: one taken jump (4 cycles) instead of two. Jumps only go forward here, so the
 * walk cannot cycle; the guard is belt and braces. Blocks threaded over stay in the list (they
 * may still have other predecessors); when a jump is left with nothing to do, isel and block placement
 * drop or fall through it. */
static void thread_pass(IrFunc *f) {
    for (Block *b = f->blocks; b; b = b->next) {
        IrInst *t = b->last;
        if (!t || t->op != IR_JMP || !t->target)
            continue;
        for (int guard = 0; guard < 64 && t->target->first && t->target->first->op == IR_JMP &&
                             t->target->first->target;
             guard++)
            t->target = t->target->first->target;
    }
}

/* run f's -O1 passes up to (not including) number upto, in order, with -O1 and not in --skip;
 * the verifier after every pass, unless --no-verify. The control flow is recomputed before each
 * pass and verify run; no pass keeps it up to date itself. */
void opt_run(IrFunc *f, int upto) {
    int tm = getenv("B32CC_TIME") != NULL; /* per-pass times to stderr */
    double tc = 0, tp = 0, tv = 0;
    for (int p = 0; opt_passes[p]; p++) {
        if (opt_level < 1 || p >= upto || opt_skipped(p))
            continue;
        double t0 = tm ? (double)clock() / CLOCKS_PER_SEC : 0, t1, t2, t3;
        ir_cfg(f);
        t1 = tm ? (double)clock() / CLOCKS_PER_SEC : 0;
        opt_passes[p](f);
        t2 = tm ? (double)clock() / CLOCKS_PER_SEC : 0;
        if (!opt_no_verify)
            ir_verify(f, opt_pass_names[p]);
        if (tm) {
            t3 = (double)clock() / CLOCKS_PER_SEC;
            fprintf(stderr, "[time] %-8s cfg %.2f pass %.2f verify %.2f\n",
                    opt_pass_names[p], t1 - t0, t2 - t1, t3 - t2);
            tc += t1 - t0; tp += t2 - t1; tv += t3 - t2;
        }
    }
    if (tm)
        fprintf(stderr, "[time] TOTAL cfg %.2f pass %.2f verify %.2f\n", tc, tp, tv);
}

/* the verifier, the doc's rules 1-5: a violation is an internal error. */
/* the verifier walked whole block lists per branch and per phi read (in_blocks) and
 * whole idom chains per read: quadratic on a function of thousands of blocks. A sorted array
 * by id answers "is it a block of the function" by binary search; an Euler tour of the
 * dominator tree (tin at entry, tout at exit, both indexed by rpo) answers "g dominates b"
 * by an interval check. */
static int blk_cmp(const void *pa, const void *pb) {
    Block *const *a = pa, *const *b = pb;
    return (*a)->id < (*b)->id ? -1 : (*a)->id > (*b)->id;
}

static int blk_in(Block **blk, int n, Block *b) {
    if (!b)
        return 0;
    int lo = 0, hi = n - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (blk[mid] == b)
            return 1;
        if (blk[mid]->id < b->id)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return 0;
}

static int dom_interval(const int *tin, const int *tout, Block *a, Block *b) {
    /* both visited in the Euler tour (rpo >= 0 means reachable, so tin/tout are set) */
    return a->rpo >= 0 && b->rpo >= 0 &&
           tin[a->rpo] <= tin[b->rpo] && tout[b->rpo] <= tout[a->rpo];
}

static void vfail(IrFunc *f, Block *b, int idx, const char *pass, const char *msg) {
    fatal("internal error: IR verify after %s: function %s, block L%d, instruction %d: %s",
          pass, f->name, b ? b->id : -1, idx, msg);
}

void ir_verify(IrFunc *f, const char *pass) {
    ir_cfg(f); /* recompute the control flow before each verifier run */
    int nblk = 0;
    for (Block *b = f->blocks; b; b = b->next)
        nblk++;
    Block **blk = xmalloc((size_t)(nblk > 0 ? nblk : 1) * sizeof *blk);
    {
        int n = 0;
        for (Block *b = f->blocks; b; b = b->next)
            blk[n++] = b;
        qsort(blk, (size_t)nblk, sizeof *blk, blk_cmp);
    }
    int *tin = xmalloc((size_t)(nblk > 0 ? nblk : 1) * sizeof *tin); /* indexed by rpo */
    int *tout = xmalloc((size_t)(nblk > 0 ? nblk : 1) * sizeof *tout);
    for (int i = 0; i < nblk; i++)
        tin[i] = tout[i] = -1;
    if (f->blocks) { /* the Euler tour: an iterative DFS over the dominator tree (b->kids) */
        Block **dstack = xmalloc((size_t)nblk * sizeof *dstack);
        int *kstack = xmalloc((size_t)nblk * sizeof *kstack);
        int top = 0, tick = 0;
        dstack[0] = f->blocks;
        kstack[0] = 0;
        tin[f->blocks->rpo] = tick++;
        while (top >= 0) {
            Block *b = dstack[top];
            if (kstack[top] < b->nkids) {
                Block *k = b->kids[kstack[top]++];
                tin[k->rpo] = tick++;
                dstack[++top] = k;
                kstack[top] = 0;
            } else {
                tout[b->rpo] = tick++;
                top--;
            }
        }
        free(dstack);
        free(kstack);
    }
    /* counting how many times each vreg is written, and where the write is */
    int *ndef = xcalloc(f->nvregs, sizeof *ndef);
    Block **def_at = xmalloc((size_t)f->nvregs * sizeof *def_at);
    int *def_idx = xmalloc((size_t)f->nvregs * sizeof *def_idx);
    for (int k = 0; k < f->nparams; k++) {
        ndef[f->params[k]] = 1;
        def_at[f->params[k]] = f->blocks; /* a parameter: written once, at the entry */
        def_idx[f->params[k]] = -1;
    }
    for (Block *b = f->blocks; b; b = b->next) {
        int idx = -1, seen_non_phi = 0;
        if (!b->first || !b->last)
            vfail(f, b, idx, pass, "an empty block");
        for (IrInst *i = b->first; i; i = i->next, idx++) {
            /* 1: every block is nonempty and ends with the one terminator */
            if (i != b->last && ir_is_terminator(i->op))
                vfail(f, b, idx, pass, "a terminator is not the block's last instruction");
            /* 2: every branch and phi from is a block of the function */
            if (i->op == IR_JMP && !blk_in(blk, nblk, i->target))
                vfail(f, b, idx, pass, "a branch's target is not a block of the function");
            if (i->op == IR_BR && (!blk_in(blk, nblk, i->target) || !blk_in(blk, nblk, i->target2)))
                vfail(f, b, idx, pass, "a branch's target is not a block of the function");
            if (i->op == IR_PHI) {
                for (int k = 0; k < i->nargs; k++)
                    if (!blk_in(blk, nblk, i->from[k]))
                        vfail(f, b, idx, pass, "a phi's from is not a block of the function");
                /* 4: a phi is only before all the other instructions of its block; in a
                 * reachable block, nargs == npreds and from is the preds, each once */
                if (seen_non_phi)
                    vfail(f, b, idx, pass, "a phi is not before all the other instructions of its block");
                if (b->rpo >= 0) {
                    if (i->nargs != b->npreds)
                        vfail(f, b, idx, pass, "a phi's nargs is not the number of predecessors");
                    /* a sorted copy of the preds, a binary search per from and a stamp:
                     * the scan of all preds per from was quadratic on a wide fan-in */
                    Block **ps = xmalloc((size_t)(b->npreds > 0 ? b->npreds : 1) * sizeof *ps);
                    char *seen = xcalloc((size_t)(b->npreds > 0 ? b->npreds : 1), 1);
                    for (int p = 0; p < b->npreds; p++)
                        ps[p] = b->preds[p];
                    qsort(ps, (size_t)b->npreds, sizeof *ps, blk_cmp);
                    for (int k = 0; k < i->nargs; k++) {
                        int lo = 0, hi = b->npreds - 1, found = -1;
                        while (lo <= hi) {
                            int mid = (lo + hi) / 2;
                            if (ps[mid] == i->from[k]) {
                                found = mid;
                                break;
                            }
                            if (ps[mid]->id < i->from[k]->id)
                                lo = mid + 1;
                            else
                                hi = mid - 1;
                        }
                        if (found < 0 || seen[found])
                            vfail(f, b, idx, pass, "a phi's from is not the block's predecessors");
                        seen[found] = 1;
                    }
                    free(ps);
                    free(seen);
                }
            } else
                seen_non_phi = 1;
            /* 3: every register in 0..nvregs-1 (ir_inst_regs lists only present ones) */
            int writes[2], nwrites, *reads, nreads;
            reads = xmalloc((size_t)(i->nargs + 2) * sizeof *reads); /* a VLA would not do: b32cc has none */
            ir_inst_regs(i, writes, &nwrites, reads, &nreads);
            for (int k = 0; k < nwrites + nreads; k++)
                if ((k < nwrites ? writes[k] : reads[k - nwrites]) >= f->nvregs)
                    vfail(f, b, idx, pass, "a register is not in the range 0..nvregs-1");
            if (b->rpo >= 0)
                for (int k = 0; k < nwrites; k++) {
                    ndef[writes[k]]++;
                    def_at[writes[k]] = b;
                    def_idx[writes[k]] = idx;
                }
            free(reads);
        }
    }
    /* 5: a vreg defined once has its definition before each read: in the same block, earlier;
     * else in a block that dominates the reader's; a phi's read of args[k] is at the end of from[k] */
    for (Block *b = f->blocks; b; b = b->next) {
        if (b->rpo < 0)
            continue;
        int idx = -1;
        for (IrInst *i = b->first; i; i = i->next, idx++) {
            int writes[2], nwrites, *reads, nreads;
            reads = xmalloc((size_t)(i->nargs + 2) * sizeof *reads); /* as above: no VLAs in b32cc */
            ir_inst_regs(i, writes, &nwrites, reads, &nreads);
            for (int k = 0; k < nreads; k++) {
                int v = reads[k];
                if (i->op == IR_PHI) {
                    /* the value at the end of from[k]: born in from[k] or a dominator of it, or a param */
                    int ok = ndef[v] == 1;
                    int dom = ok && (def_at[v] == i->from[k] ||
                                     dom_interval(tin, tout, def_at[v], i->from[k]));
                    ok = ok && dom;
                    for (int p = 0; !ok && p < f->nparams; p++)
                        ok = f->params[p] == v;
                    if (!ok)
                        vfail(f, b, idx, pass, "a phi reads a register defined outside its predecessor");
                    continue;
                }
                if (ndef[v] == 0)
                    vfail(f, b, idx, pass, "a read of a register defined nowhere");
                if (ndef[v] != 1)
                    continue;
                Block *g = def_at[v];
                int dom = 0;
                if (g == b)
                    dom = def_idx[v] <= idx; /* a parameter is defined before the block's first instruction */
                else
                    dom = dom_interval(tin, tout, g, b); /* the Euler tour, not the idom walk */
                if (!dom)
                    vfail(f, b, idx, pass, "a read of a register defined later than the read");
            }
            free(reads);
        }
    }
    free(ndef);
    free(def_at);
    free(def_idx);
    free(blk);
    free(tin);
    free(tout);
}

/* loop-invariant code motion for addresses and wide constants. IR_GLOBAL and an IR_CONST
 * that isel cannot use as an immediate (wider than 16 bits, see fits16) move out of the
 * natural loop that computes them again every iteration: to the end of the header's single
 * predecessor outside the loop when that block jumps only to the header, else to a new
 * preheader block. A value moves only when every use is inside the loop (a phi's use counts
 * at its from block). --ir-trace prints, per function, the loops and the values found. */
static void licm_pass(IrFunc *f);

/* small leaf functions inlined. A call costs 12-16 instructions
 * of prologue and epilogue and only r8-r11 survive it, so a call of a small function of one block
 * that calls nothing is replaced by a copy of its body before the IR passes, which then clean it
 * up as if it had been written in place. */
#define INLINE_MAX 64 /* a callee has at most this many instructions (piece_cell: 62) */

/* can the callee g be inlined? All of the doc's conditions on the callee: it is defined and
 * not a runtime one and not variadic; it has exactly one block, ending in the one IR_RET; no call,
 * no vastart, no branch, no phi, no 64-bit half, no wide register; at most INLINE_MAX instructions. */
static int inline_ok(const IrFunc *g) {
    if (!strncmp(g->name, "__b32_", 6) || g->is_variadic)
        return 0;
    if (!g->blocks || g->blocks->next)
        return 0; /* exactly one block */
    Block *b = g->blocks;
    int n = 0, rets = 0;
    for (IrInst *i = b->first; i; i = i->next) {
        n++;
        if (i->op == IR_RET)
            rets++;
        if (i->op == IR_CALL || i->op == IR_CALLI || i->op == IR_VASTART || i->op == IR_JMP ||
            i->op == IR_BR || i->op == IR_PHI || i->d2 >= 0 ||
            i->op == IR_GETSP || i->op == IR_SETSP) /* a VLA callee is not inlined */
            return 0;
    }
    if (rets != 1 || b->last->op != IR_RET || n > INLINE_MAX)
        return 0;
    for (int v = 0; v < g->nvregs; v++)
        if (g->wide && g->wide[v])
            return 0;
    return 1;
}

/* inline the calls of f that the rule above allows, each by a copy of the callee's body in
 * place of the call. A void callee is inlineable too: its ret becomes
 * nothing (a void call's destination vreg is never read, so nothing needs defining). The callee
 * stays in the program (other calls, its address); the walk goes on after the copy, which holds
 * no call. */
/* the multi-block inliner, defined below inline_calls */
static void inline_multi(IrFunc *f, Block *b, IrInst *prev, IrInst *i, IrFunc *g);
static int inline_multi_ok(const IrFunc *g);
static int block_index(Block **garr, int nb, Block *b);

static void inline_calls(IrFunc *f, IrProgram *prog) {
    for (Block *b = f->blocks; b; b = b->next) {
        IrInst *i = b->first, *prev = NULL;
        while (i) {
            IrInst *nx = i->next;
            IrFunc *g = NULL;
            if (i->op == IR_CALL)
                for (IrFunc *x = prog->funcs; x; x = x->next)
                    if (!strcmp(x->name, i->sym)) {
                        g = x;
                        break;
                    }
            if (!g || g == f || i->nargs != g->nparams) {
                prev = i;
                i = nx;
                continue;
            }
            if (!inline_ok(g) || i->d2 >= 0) {
                /* the callee with several blocks, or a call with a 64-bit result; the
                 * walk goes on when it reaches the continuation, appended after this block */
                if (inline_multi_ok(g)) {
                    inline_multi(f, b, prev, i, g);
                    break;
                }
                prev = i;
                i = nx;
                continue;
            }
            /* step 1: a new vreg for each of g's, in order; a new slot for each of g's, the
             * first slot0, with its size and alignment */
            int *map = xmalloc((size_t)g->nvregs * sizeof *map);
            for (int v = 0; v < g->nvregs; v++)
                map[v] = ir_new_vreg(f);
            int slot0 = f->nslots;
            for (int k = 0; k < g->nslots; k++)
                ir_new_slot(f, g->slots[k].size, g->slots[k].align);
            IrInst *cfirst = NULL, *clast = NULL;
            /* step 2: the call's arguments go to the callee's parameter registers */
            for (int k = 0; k < g->nparams; k++)
                if (g->params[k] >= 0) {
                    IrInst *ni = xcalloc(1, sizeof *ni);
                    ni->op = IR_COPY;
                    ni->d = map[g->params[k]];
                    ni->a = i->args[k];
                    ni->b = ni->d2 = -1;
                    if (clast)
                        clast->next = ni;
                    else
                        cfirst = ni;
                    clast = ni;
                }
            /* step 3: the body, copied whole with d, a, b and the args mapped and the slots
             * moved; the final ret becomes the copy of the call's destination, or nothing */
            for (IrInst *x = g->blocks->first; x; x = x->next) {
                if (x->op == IR_RET) {
                    if (i->d >= 0 && x->a >= 0) {
                        IrInst *ni = xcalloc(1, sizeof *ni);
                        ni->op = IR_COPY;
                        ni->d = i->d;
                        ni->a = map[x->a];
                        ni->b = ni->d2 = -1;
                        if (clast)
                            clast->next = ni;
                        else
                            cfirst = ni;
                        clast = ni;
                    }
                    continue;
                }
                IrInst *ni = xcalloc(1, sizeof *ni);
                *ni = *x;
                ni->next = NULL;
                ni->d = x->d >= 0 ? map[x->d] : -1;
                ni->a = x->a >= 0 ? map[x->a] : -1;
                ni->b = x->b >= 0 ? map[x->b] : -1;
                if (x->op == IR_SLOT)
                    ni->slot = x->slot + slot0;
                if (x->nargs > 0) {
                    ni->args = xmalloc((size_t)x->nargs * sizeof *ni->args);
                    for (int k = 0; k < x->nargs; k++)
                        ni->args[k] = x->args[k] >= 0 ? map[x->args[k]] : -1;
                }
                if (clast)
                    clast->next = ni;
                else
                    cfirst = ni;
                clast = ni;
            }
            free(map);
            /* step 4: the copy takes the call's place; the walk goes on after the copy */
            if (cfirst) {
                if (prev)
                    prev->next = cfirst;
                else
                    b->first = cfirst;
                clast->next = nx;
            } else if (prev)
                prev->next = nx;
            else
                b->first = nx;
            if (i == b->last)
                b->last = clast ? clast : prev;
            prev = clast ? clast : prev;
            i = nx;
        }
    }
}

/* a callee with a few blocks and no calls, and its block and
 * instruction counts. The limits are measured, not chosen yet. */
static void inline_counts(const IrFunc *g, int *nb, int *n) {
    *nb = 0;
    *n = 0;
    for (Block *b = g->blocks; b; b = b->next) {
        (*nb)++;
        for (IrInst *i = b->first; i; i = i->next)
            (*n)++;
    }
}

#define INLINE_MB_BLOCKS 24  /* the callee has at most this many blocks (q_mul: 10) */
#define INLINE_MB_INSTRS 350 /* and at most this many instructions (q_mul: 314 before the passes) */

static int inline_multi_ok(const IrFunc *g) {
    if (!strncmp(g->name, "__b32_", 6) || g->is_variadic || !g->blocks)
        return 0;
    int nb = 0, n = 0;
    inline_counts(g, &nb, &n);
    if (nb > INLINE_MB_BLOCKS || n > INLINE_MB_INSTRS)
        return 0;
    for (Block *b = g->blocks; b; b = b->next) {
        if (!b->last || !ir_is_terminator(b->last->op))
            return 0;
        for (IrInst *i = b->first; i; i = i->next)
            if (i->op == IR_CALL || i->op == IR_CALLI || i->op == IR_VASTART ||
                i->op == IR_GETSP || i->op == IR_SETSP)
                return 0;
    }
    return 1;
}

/* inline a call of a callee with a few blocks (inline_multi_ok). The call's block is split
 * at the call: the instructions after it move to a new block, the continuation, which ends with
 * the call's block's old terminator. The callee's blocks are copied with fresh vregs, slots and
 * blocks; a new block copies the arguments into the parameters and jumps to the copy of the
 * callee's entry; each IR_RET becomes a copy into the call's destination (d and d2) and a jump
 * to the continuation. A phi elsewhere that named the call's block names the continuation now
 * (the call's block reaches it only through it). The new blocks are appended to the function, so
 * the walk of inline_calls reaches them: the callee's hold no calls, the continuation's may. */
static IrInst *copy_into(IrInst **cf, IrInst **cl, IrInst *ni) {
    ni->next = NULL;
    if (*cl)
        (*cl)->next = ni;
    else
        *cf = ni;
    *cl = ni;
    return ni;
}

static void inline_multi(IrFunc *f, Block *b, IrInst *prev, IrInst *i, IrFunc *g) {
    /* the callee's blocks, in order, and the callee's own list */
    int nb = 0, n = 0;
    inline_counts(g, &nb, &n);
    Block **garr = xmalloc((size_t)nb * sizeof *garr);
    Block **narr = xmalloc((size_t)nb * sizeof *narr);
    int t = 0;
    for (Block *gb = g->blocks; gb; gb = gb->next)
        garr[t++] = gb;
    /* step 1: a new vreg per vreg of g (wide stays wide), a new slot per slot */
    int *map = xmalloc((size_t)g->nvregs * sizeof *map);
    for (int v = 0; v < g->nvregs; v++)
        map[v] = (g->wide && g->wide[v]) ? ir_new_vreg64(f) : ir_new_vreg(f);
    int slot0 = f->nslots;
    for (int k = 0; k < g->nslots; k++)
        ir_new_slot(f, g->slots[k].size, g->slots[k].align);
    for (t = 0; t < nb; t++)
        narr[t] = ir_new_block(f);
    /* the split: the continuation takes the instructions after the call */
    Block *cont = ir_new_block(f);
    cont->first = i->next;
    IrInst *x = cont->first;
    while (x->next)
        x = x->next;
    cont->last = x;
    IrInst *j = xcalloc(1, sizeof *j);
    j->op = IR_JMP;
    j->target = cont;
    j->d = j->a = j->b = j->d2 = -1;
    if (prev)
        prev->next = j;
    else
        b->first = j;
    b->last = j;
    /* phis that named the call's block name the continuation now */
    for (Block *z = f->blocks; z; z = z->next)
        for (IrInst *p = z->first; p; p = p->next)
            if (p->op == IR_PHI)
                for (int k = 0; k < p->nargs; k++)
                    if (p->from[k] == b)
                        p->from[k] = cont;
    /* the entry: the call's arguments into the parameters, then a jump to the callee's entry */
    Block *e = ir_new_block(f);
    IrInst *ef = NULL, *el = NULL;
    for (int k = 0; k < g->nparams; k++)
        if (g->params[k] >= 0) {
            IrInst *ni = xcalloc(1, sizeof *ni);
            ni->op = IR_COPY;
            ni->d = map[g->params[k]];
            ni->a = i->args[k];
            ni->b = ni->d2 = -1;
            copy_into(&ef, &el, ni);
        }
    IrInst *jt = xcalloc(1, sizeof *jt);
    jt->op = IR_JMP;
    jt->target = narr[0];
    jt->d = jt->a = jt->b = jt->d2 = -1;
    copy_into(&ef, &el, jt);
    e->first = ef;
    e->last = el;
    j->target = e; /* the call's block ends with the jump to the entry copy */
    /* each of the callee's blocks, copied with the maps */
    for (t = 0; t < nb; t++) {
        Block *gb = garr[t], *cb = narr[t];
        IrInst *cf = NULL, *cl = NULL;
        for (IrInst *xi = gb->first; xi; xi = xi->next) {
            IrInst *ni;
            if (xi->op == IR_RET) {
                if (i->d >= 0 && xi->a >= 0) {
                    ni = xcalloc(1, sizeof *ni);
                    ni->op = IR_COPY;
                    ni->d = i->d;
                    ni->a = map[xi->a];
                    ni->b = ni->d2 = -1;
                    copy_into(&cf, &cl, ni);
                }
                if (i->d2 >= 0 && xi->d2 >= 0) {
                    ni = xcalloc(1, sizeof *ni);
                    ni->op = IR_COPY;
                    ni->d = i->d2;
                    ni->a = map[xi->d2];
                    ni->b = ni->d2 = -1;
                    copy_into(&cf, &cl, ni);
                }
                ni = xcalloc(1, sizeof *ni);
                ni->op = IR_JMP;
                ni->target = cont;
                ni->d = ni->a = ni->b = ni->d2 = -1;
                copy_into(&cf, &cl, ni);
                continue;
            }
            ni = xcalloc(1, sizeof *ni);
            *ni = *xi;
            ni->next = NULL;
            ni->d = xi->d >= 0 ? map[xi->d] : -1;
            ni->a = xi->a >= 0 ? map[xi->a] : -1;
            ni->b = xi->b >= 0 ? map[xi->b] : -1;
            if (xi->op == IR_SLOT)
                ni->slot = xi->slot + slot0;
            if (xi->nargs > 0) {
                ni->args = xmalloc((size_t)xi->nargs * sizeof *ni->args);
                for (int k = 0; k < xi->nargs; k++)
                    ni->args[k] = xi->args[k] >= 0 ? map[xi->args[k]] : -1;
            }
            if (xi->op == IR_JMP || xi->op == IR_BR) {
                ni->target = narr[block_index(garr, nb, xi->target)];
                if (xi->op == IR_BR)
                    ni->target2 = narr[block_index(garr, nb, xi->target2)];
            }
            if (xi->op == IR_PHI) {
                ni->from = xmalloc((size_t)xi->nargs * sizeof *ni->from);
                for (int k = 0; k < xi->nargs; k++)
                    ni->from[k] = narr[block_index(garr, nb, xi->from[k])];
            }
            copy_into(&cf, &cl, ni);
        }
        cb->first = cf;
        cb->last = cl;
    }
    free(map);
    free(garr);
    free(narr);
}

/* the index of b in garr[0..nb) */
static int block_index(Block **garr, int nb, Block *b) {
    for (int k = 0; k < nb; k++)
        if (garr[k] == b)
            return k;
    fatal("inline: a branch or phi names a block outside the callee");
    return -1;
}

/* under --ir-trace, every call the inliner would consider, with its callee's shape */
static void inline_list(IrProgram *prog) {
    for (IrFunc *f = prog->funcs; f; f = f->next)
        for (Block *b = f->blocks; b; b = b->next)
            for (IrInst *i = b->first; i; i = i->next) {
                if (i->op != IR_CALL)
                    continue;
                IrFunc *g = NULL;
                for (IrFunc *x = prog->funcs; x; x = x->next)
                    if (!strcmp(x->name, i->sym)) {
                        g = x;
                        break;
                    }
                if (!g || g == f || i->nargs != g->nparams)
                    continue;
                int nb, n;
                inline_counts(g, &nb, &n);
                fprintf(stderr, "inline-cand %s -> %s: %d blocks %d instrs single=%d multi=%d\n",
                        f->name, g->name, nb, n, inline_ok(g), inline_multi_ok(g));
            }
}

/* does s dominate b? (s and b are reachable; the walk goes up the idom chain) */
static int licm_doms(Block *s, Block *b) {
    for (; b; b = b->idom)
        if (b == s)
            return 1;
    return 0;
}

/* what may move out of a loop: IR_GLOBAL (an address) only. A wide IR_CONST costs more
 * at the placement (a frame-slot read per use) than the immediate it saves (coremark). */
static int licm_is_cmp(int op) {
    return op == IR_EQ || op == IR_NE || op == IR_LTS || op == IR_LES || op == IR_LTU || op == IR_LEU;
}

/* A wide constant is worth hoisting only when every in-loop use is a
 * comparison: the loop-condition idiom (const k; c = x <u k; br c).
 * Masks and moduli (crcu8's | 32768, coremark's & 65535, % 65536) are
 * cheap in the loop and cost more hoisted (live range, slot reads). */
static int licm_cmp_uses(const IrFunc *f, int d) {
    int n = 0;
    Block *x;
    IrInst *q;
    for (x = f->blocks; x; x = x->next) {
        for (q = x->first; q; q = q->next) {
            if (q->a == d || q->b == d) {
                if (!licm_is_cmp(q->op))
                    return 0;
                n++;
            }
        }
    }
    return n > 0;
}

static int licm_hoistable(const IrInst *i, const IrFunc *f) {
    if (i->d < 0)
        return 0;
    if (i->op == IR_GLOBAL)
        return 1;
    return i->op == IR_CONST && i->imm > 32767 && i->imm <= 2147483647 && licm_cmp_uses(f, i->d);
}

/* a natural loop: the header and the blocks that reach the back edge's source without
 * passing through the header. `in` is indexed by rpo. */
typedef struct {
    Block *hdr;
    char *in;
    int n; /* the blocks beyond the header */
} LicmLoop;

/* is every use of vreg v inside the loop `in`? A phi's use of args[k] is at the end of
 * from[k], not in the phi's block; a use in an unreachable block blocks the move. */
static int licm_uses_inside(IrFunc *f, const char *in, int v) {
    for (Block *y = f->blocks; y; y = y->next) {
        int yes = y->rpo >= 0 && in[y->rpo];
        for (IrInst *j = y->first; j; j = j->next) {
            if (j->op == IR_PHI) {
                for (int k = 0; k < j->nargs; k++) {
                    Block *fr = j->from[k];
                    if (j->args[k] == v && (fr->rpo < 0 || !in[fr->rpo]))
                        return 0;
                }
            } else if (!yes && (j->a == v || j->b == v || j->d2 == v)) {
                for (int k = 0; k < j->nargs; k++)
                    if (j->args[k] == v)
                        return 0;
                return 0;
            }
        }
    }
    return 1;
}

/* put i before b's terminator (after the block's other instructions; b->last stays) */
static void licm_insert_before_end(Block *b, IrInst *i) {
    if (b->first == b->last) {
        b->first = i; /* the terminator alone */
    } else {
        IrInst *x = b->first;
        while (x->next != b->last)
            x = x->next;
        x->next = i;
    }
    i->next = b->last;
}

/* take i out of b; prev is the instruction before i, NULL at the block's start. What
 * moves is never the terminator, so b->last does not change. */
static void licm_unlink(Block *b, IrInst *prev, IrInst *i) {
    if (prev)
        prev->next = i->next;
    else
        b->first = i->next;
    i->next = NULL;
}

/* may a def of vreg v move? The IR here is not in full SSA: a ternary's two arms
 * can define the same temp (`v183 = const 2147483647` in one arm, `v183 = v267` in the other)
 * and the join reads it once with no phi. Redirecting the join's read to a moved copy of one
 * def then gives the join the other arm's value (gen7405_0157, min1.c). So only a vreg with
 * exactly one def, written by nothing else (d2 is a second destination), may move. */
/* the memo of licm_uses_inside for one loop's queries: 0 unknown,
 * 1 no, 2 yes. A hoist moves its instruction out of the loop, so a cached
 * "yes" of any of its operands is stale and drops to 0; a "no" stays (the
 * outside use is still there). */
static int licm_uses_memo(IrFunc *f, const char *in, int v, char *memo) {
    if (memo[v])
        return memo[v] == 2;
    int r = licm_uses_inside(f, in, v);
    memo[v] = (char)(r + 1);
    return r;
}

/* the merge of two moved defs (the same global at the same placement into one)
 * is gone for good. With it correct (licm_movable_def) it is still slower: sharing one vreg
 * between the two sites' reads lengthens the live range and ralloc then emits more
 * instructions (cc-bench: tetris-ga +0.3%, w3d +0.8%). It stays off in licm; a CSE or GVN
 * that shares values must measure the same way. */

static void licm_pass(IrFunc *f) {
    if (f->nreach < 2)
        return;
    int nb = 0;
    for (Block *b = f->blocks; b; b = b->next)
        nb++;
    int *wl = xmalloc((size_t)(2 * nb + 1) * sizeof *wl); /* the worklist: one entry per edge */
    /* the def count of every vreg once (a hoist moves a def, it never
     * changes the count): replaces licm_movable_def's full-function scan per
     * candidate. */
    int *ndef = xcalloc((size_t)(f->nvregs ? f->nvregs : 1), sizeof *ndef);
    for (Block *y = f->blocks; y; y = y->next)
        for (IrInst *j = y->first; j; j = j->next) {
            if (j->d >= 0)
                ndef[j->d]++;
            if (j->d2 >= 0)
                ndef[j->d2]++;
        }
    LicmLoop *loops = NULL;
    int nloops = 0, lcap = 0;
    /* the back edges: an edge to a block that dominates its source; one loop per back edge */
    for (int i = 0; i < f->nreach; i++) {
        Block *b = f->rpo_order[i];
        for (int k = 0; k < b->nsuccs; k++) {
            Block *h = b->succs[k];
            if (!licm_doms(h, b))
                continue;
            char *in = xcalloc((size_t)f->nreach, 1);
            int top = 0, n = 0;
            in[h->rpo] = 1;
            wl[top++] = b->rpo;
            while (top) {
                int r = wl[--top];
                if (in[r])
                    continue;
                in[r] = 1;
                n++;
                Block *x = f->rpo_order[r];
                if (x == h)
                    continue; /* the walk does not cross the header */
                for (int j = 0; j < x->npreds; j++)
                    if (!in[x->preds[j]->rpo])
                        wl[top++] = x->preds[j]->rpo;
            }
            if (nloops == lcap) {
                lcap = lcap ? 2 * lcap : 8;
                loops = realloc(loops, (size_t)lcap * sizeof *loops);
                if (!loops)
                    fatal("out of memory");
            }
            loops[nloops].hdr = h;
            loops[nloops].in = in;
            loops[nloops].n = n;
            nloops++;
        }
    }
    free(wl);

    /* the moves: the smallest loop first, so a value of nested loops lands in the innermost
     * placement; each loop's membership was computed before any edit and stays valid (the
     * pass never recomputes rpo, and the scans go by the blocks' terminators, not preds) */
    for (int i = 1; i < nloops; i++)
        for (int j = i; j > 0 && loops[j].n < loops[j - 1].n; j--) {
            LicmLoop t = loops[j];
            loops[j] = loops[j - 1];
            loops[j - 1] = t;
        }
    int nval = 0, ncaseA = 0, nnone = 0;
    for (int li = 0; li < nloops; li++) {
        LicmLoop *lp = &loops[li];
        Block *h = lp->hdr;
        char *in = lp->in;
        /* the header's predecessors outside the loop that jump to it */
        int nout = 0;
        Block *p = NULL;
        for (Block *x = f->blocks; x; x = x->next) {
            if (x->rpo < 0 || in[x->rpo] || !x->last)
                continue;
            IrInst *t = x->last;
            if ((t->op == IR_JMP && t->target == h) ||
                (t->op == IR_BR && (t->target == h || t->target2 == h))) {
                nout++;
                p = x;
            }
        }
        if (h == f->blocks || !nout) {
            nnone++;
            free(in);
            continue;
        }
        /* small loops are not worth it (the def at the placement runs on every entry);
         * a very big loop only moves defs every entry must pass, on the loop's straight path
         * (coremark __t9_format's format-only defs cost +180 instrs when moved). */
        int lsz = 0;
        for (Block *y = f->blocks; y; y = y->next)
            if (y->rpo >= 0 && in[y->rpo])
                for (IrInst *j = y->first; j; j = j->next)
                    lsz++;
        if (lsz < 12) {
            free(in);
            continue;
        }
        char *safe = xcalloc((size_t)f->nreach, 1);
        char *umemo = xcalloc((size_t)(f->nvregs ? f->nvregs : 1), sizeof *umemo);
        {
            int *w2 = xmalloc((size_t)(f->nreach ? f->nreach : 1) * sizeof *w2);
            int top = 0;
            safe[h->rpo] = 1;
            w2[top++] = h->rpo;
            while (top) {
                Block *y = f->rpo_order[w2[--top]];
                for (int j = 0; j < y->npreds; j++) {
                    Block *p2 = y->preds[j];
                    if (p2->rpo < 0 || !in[p2->rpo] || safe[p2->rpo] || !p2->last)
                        continue;
                    if (p2->last->op != IR_JMP || p2->last->target != y)
                        continue; /* a BR may take the other way: not every entry passes */
                    safe[p2->rpo] = 1;
                    w2[top++] = p2->rpo;
                }
            }
            free(w2);
        }
        /* the placement: the end of the header's one outside predecessor that jumps
         * only to the header; a loop that has none moves nothing. A preheader block would
         * work but no loop measured here needed one (the counts say 0), and it would need
         * phi rewiring, so the pass does not build one. */
        if (!(nout == 1 && p->nsuccs == 1 && p->last->op == IR_JMP && p->last->target == h)) {
            nnone++;
            free(safe);
            free(in);
            continue;
        }
        Block *place = p; /* the pred outside, at the end of it */
        ncaseA++;
        /* the values of the loop that can move: every use inside the loop */
        for (Block *x = f->blocks; x; x = x->next) {
            if (x->rpo < 0 || !in[x->rpo])
                continue;

            IrInst *prev = NULL;
            for (IrInst *i = x->first, *nx; i; i = nx) {
                nx = i->next;
                if (!licm_hoistable(i, f) || ndef[i->d] != 1 ||
                    !licm_uses_memo(f, in, i->d, umemo) || (lsz > 300 && !safe[x->rpo])) {
                    prev = i;
                    continue;
                }
                if (ir_trace) { /* what moved, from where, how often it is read */
                    int nins = 0, nuse = 0;
                    for (IrInst *j = x->first; j; j = j->next)
                        nins++;
                    for (Block *y = f->blocks; y; y = y->next)
                        if (y->rpo >= 0 && in[y->rpo])
                            for (IrInst *j = y->first; j; j = j->next) {
                                if (j->a == i->d || j->b == i->d || j->d2 == i->d)
                                    nuse++;
                                for (int k = 0; k < j->nargs; k++)
                                    if (j->args[k] == i->d)
                                        nuse++;
                            }
                    fprintf(stderr,
                            "  licm-hoist %s: %s v%d from L%d (%d ins, %d uses, loop %d ins)"
                            " to L%d%s\n",
                            f->name, i->sym, i->d, x->id, nins, nuse, lsz, place->id,
                            place == f->blocks ? " (entry)" : "");
                }
                licm_unlink(x, prev, i); /* prev stays: it is before i's successor now */
                licm_insert_before_end(place, i);
                for (int k = 0; k < 3 + i->nargs; k++) { /* the memo's stale "yes"es: */
                    int v = k == 0 ? i->a : k == 1 ? i->b : k == 2 ? i->d2 : i->args[k - 3];
                    if (v >= 0 && umemo[v] == 2)
                        umemo[v] = 0;
                }
                nval++;
            }
        }
        free(safe);
        free(umemo);
        free(in);
    }
    if (ir_trace)
        fprintf(stderr,
                "licm %s: %d loops, %d values, %d pred-end %d no-place\n",
                f->name, nloops, nval, ncaseA, nnone);
    free(ndef);
    free(loops);
}

/* the driver (no passes yet): every function in prog->funcs, the first opt_limit of them
 * with the passes, and the verifier after legal, unless --no-verify. */
void opt_program(IrProgram *prog) {
    if (opt_level >= 1 && !opt_skipped(opt_pass("inline"))) { /* before the passes */
        if (ir_trace)
            inline_list(prog); /* the candidates, to stderr, no change in the output */
        for (IrFunc *f = prog->funcs; f; f = f->next)
            inline_calls(f, prog);
    }
    int n = 0;
    for (IrFunc *f = prog->funcs; f; f = f->next) {
        if (opt_limit >= 0 && n++ >= opt_limit)
            break;
        if (!opt_no_verify)
            ir_verify(f, "legal"); /* it computes the CFG itself */
        else
            ir_cfg(f); /* with the verifier off, emit still needs the CFG (-O0) */
        opt_run(f, 1000000);
    }
    ssa_m2r_release(); /* the shared worklist buffers die before emit */
}

/* sink a pure register def to the lowest place in its block that no
 * instruction below reads its dest. The RA's rule-4 edge counts a store's
 * address read against every def above it: in R_DrawSpan `v115 = v150 + 1`
 * sits above `store1 [v150]`, so v150 is live at the def and the loop's dest
 * copy (v150 = v115 in the latch) can never coalesce with it. Below the
 * store the source dies at the def, the pair stops interfering and the
 * allocator merges the copy away. V_DrawPatch's inner loop has the same
 * shape (`*dest = *source++; dest += SCREENWIDTH`). */
static int sink_pure(IrOp op) {
    switch (op) {
    case IR_ADD: case IR_SUB: case IR_MUL: case IR_MULHU:
    case IR_DIVS: case IR_DIVU: case IR_MODS: case IR_MODU:
    case IR_AND: case IR_OR: case IR_XOR:
    case IR_SHL: case IR_SHR: case IR_SAR:
    case IR_NEG: case IR_NOT:
    case IR_SEXT: case IR_ZEXT: case IR_SEXT64: case IR_ZEXT64: case IR_TRUNC64:
        return 1;
    default:
        return 0;
    }
}

/* the constant of a pointer plus a constant goes into the load's or the
 * store's offset: `add r1 K r3; read 0 r3 r4` becomes `read K r1 r4`. The
 * address must be written by one add in this block, before the memory op (so
 * the def map below holds only defs seen so far, and one write per block).
 * The add's result may have other uses: then it stays, and only the memory op
 * changes; when this memory op was its only use, the add goes with it. A
 * constant does not lower to an instruction (isel records it), so a dead
 * constant needs no removal. The offset field is 16 bits sign-extended
 * (b32as/encode.c); an offset outside [-32768, 32767] keeps the add. */
static void offold_pass(IrFunc *f) {
    /* how many times each vreg is read, so an add with one use can go */
    int *uses = xcalloc((size_t)f->nvregs + 1, sizeof *uses);
    for (Block *b = f->blocks; b; b = b->next)
        for (IrInst *i = b->first; i; i = i->next) {
            if (i->a >= 0)
                uses[i->a]++;
            if (i->b >= 0)
                uses[i->b]++;
            for (int t = 0; t < i->nargs; t++)
                if (i->args[t] >= 0)
                    uses[i->args[t]]++;
        }
    IrInst **def = xcalloc((size_t)f->nvregs + 1, sizeof *def);   /* the block's write of a vreg */
    IrInst **dprev = xcalloc((size_t)f->nvregs + 1, sizeof *dprev); /* the instruction before it */
    for (Block *b = f->blocks; b; b = b->next) {
        IrInst *prev = NULL;
        for (IrInst *i = b->first; i; prev = i, i = i->next) {
            if (i->d >= 0) {
                def[i->d] = def[i->d] ? NULL : i; /* a second write in the block: ambiguous */
                dprev[i->d] = prev;
            }
            if (i->op != IR_LOAD && i->op != IR_STORE)
                continue;
            IrInst *ad = i->a >= 0 ? def[i->a] : NULL;
            if (!ad || (ad->op != IR_ADD && ad->op != IR_SUB))
                continue;
            int kon = ad->b >= 0 && def[ad->b] && def[ad->b]->op == IR_CONST ? ad->b
                   : ad->a >= 0 && def[ad->a] && def[ad->a]->op == IR_CONST ? ad->a
                   : -1;
            if (kon < 0 || (ad->op == IR_SUB && kon == ad->a)) /* K - base is no address */
                continue;
            int64_t k = def[kon]->imm;
            int64_t ni = i->imm + (ad->op == IR_SUB && kon == ad->b ? -k : k);
            if (ni < -32768 || ni > 32767)
                continue;
            i->imm = ni;
            i->a = kon == ad->a ? ad->b : ad->a;
            if (uses[ad->d] == 1) { /* only this memory op read it: the add goes */
                if (dprev[ad->d])
                    dprev[ad->d]->next = ad->next;
                else
                    b->first = ad->next;
                def[ad->d] = NULL;
                def[kon] = NULL; /* the add's constant, with it */
            }
        }
        for (IrInst *i = b->first; i; i = i->next) /* clear the map for the next block */
            if (i->d >= 0) {
                def[i->d] = NULL;
                dprev[i->d] = NULL;
            }
    }
    free(def);
    free(dprev);
    free(uses);
}

static void sink_pass(IrFunc *f) {
    for (Block *b = f->blocks; b; b = b->next) {
        int n = 0;
        for (IrInst *j = b->first; j; j = j->next)
            n++;
        if (n < 2)
            continue;
        IrInst **v = xmalloc((size_t)n * sizeof *v);
        int k = 0;
        for (IrInst *j = b->first; j; j = j->next)
            v[k++] = j;
        /* one pass, bottom to top: a def sinks to just above its first reader
         * below it; the defs it jumps over sit below its old spot and were
         * already settled, so the done stamps keep them from being pulled
         * down again (without the stamps they and the sunk def swap for
         * ever, as they did in the first two versions of this pass) */
        char *done = xcalloc((size_t)f->nvregs + 1, 1);
        for (k = n - 1; k >= 0; k--) {
            IrInst *i = v[k];
            if (!sink_pure(i->op) || i->d < 0 || i->d >= f->nvregs || done[i->d])
                continue;
            done[i->d] = 1;
            while (k + 1 < n) { /* down past everything that does not read it */
                IrInst *m = v[k + 1];
                /* a load is a barrier. Sinking a pure def past a load
                 * moves its reader away from the loaded value and stretches
                 * the load's live range to the bottom of the block: in a
                 * `s = s*31 + gk` chain every def sinks past the next
                 * iteration's loads, so all n loaded globals stay live at
                 * once and the allocator's rule 4 (ra.c) emits ~n^2 edges (globals 4096: 67M).
                 * Stores stay passable: sinking moves a def past a store. */
                if (m->op == IR_RET || m->op == IR_JMP || m->op == IR_BR
                    || m->op == IR_LOAD)
                    break;
                int reads = (m->a == i->d || m->b == i->d);
                for (int t = 0; !reads && t < m->nargs; t++)
                    if (m->args[t] == i->d)
                        reads = 1;
                if (reads)
                    break;
                v[k] = m;
                v[k + 1] = i;
                k++;
            }
        }
        b->first = v[0];
        for (k = 0; k < n; k++)
            v[k]->next = k + 1 < n ? v[k + 1] : NULL;
        free(v);
        free(done);
    }
}
