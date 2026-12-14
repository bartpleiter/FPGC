/* ra.c: the global register allocator, by graph colouring. The comments below name
 * its rules by number:
 *   1. Nodes: one per virtual register, plus r0-r15 precoloured. Only r1-r11 are
 *      given to vregs. A vreg named by M_ARG or M_ARGADDR keeps its home.
 *   2. Reads and writes of an instruction, the reads before the writes; a call
 *      writes r1-r7, r12 and r15.
 *   3. Liveness over all vregs and r1-r11, iterated until nothing changes.
 *   4. Interference: walking each block backwards, a node an instruction writes
 *      interferes with every node live there, except the source of a copy.
 *   5. Colouring: Briggs' optimistic simplify and select with k = 11 (r1-r11). When
 *      a spill finds no free scratch register, the function is coloured again with
 *      k = 10 (r2-r10), which leaves r1 and r11 as spill scratch.
 *   6. Spilling: a spilled vreg lives in its home. Each read loads it into a free
 *      scratch register just before, each write stores it just after.
 *   7. Spill cost: the sum of 8^min(depth, 3) over the vreg's operands.
 *   8. After colouring, a copy whose source and destination got the same register
 *      is deleted.
 *   9. Conservative coalescing of copies (Briggs), and rematerialization of a vreg
 *      defined only by a constant or a global's address.
 * --ra-dump prints the graph. */
#include "b32cc.h"
#include "mir.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h> /* INT_MAX, the graph's offset bound */

int mir_ra_dump;      /* --ra-dump */
int mir_ralloc_graph; /* --ralloc=graph */

/* C99 (b32cc's own rule): ctz of a nonzero unsigned */
static int ctz32(unsigned x)
{
    int n = 0;
    while (!(x & 1)) { x >>= 1; n++; }
    return n;
}

/* the footprint: every allocation is registered, so B is the peak bytes.
 * The graph: vregs are nodes 0..nv-1, preg rN is nv+N, edges only to r1-r11;
 * up to 64 KiB a triangular bit matrix, above it a pair list sorted at the
 * end (membership by sorted search in the adjacency lists) */
#define RA_MAXALLOC 2048
static void *ra_ptr[RA_MAXALLOC];
static long ra_sz[RA_MAXALLOC];
static int ra_np;
static long ra_cur, ra_peak;
static int ra_nv, ra_N, ra_use_mat;
static unsigned *ra_mat;
static int *ra_adj, *ra_ado; /* the adjacency lists beside the matrix */
static int *ra_pairs;
static long ra_npr, ra_cpr;
static int ra_pr_idx = -1; /* the pair list's registration */
/* the pair path kept every record in a list, sorted it, and built the
 * adjacency from it (live2048: 128 MB + 117 MB): instead, a counting pass
 * over rule 4 (ra_ecount 1), a fill into one packed CSR (ra_ecount 2). */
static int ra_ecount; static unsigned short *ra_p16; static int *ra_fcur;

/* heap sort one CSR row; libc qsort's memmove cost 19% of lvm.c's model steps. */
static void ra_dsw(unsigned short *a, long x, long y)
{ unsigned short t = a[x]; a[x] = a[y]; a[y] = t; }
static void ra_ddown(unsigned short *a, long n, long i)
{
    while (2 * i + 1 < n) {
        long c = 2 * i + 1;
        if (c + 1 < n && a[c + 1] > a[c]) c++;
        if (a[c] <= a[i]) return;
        ra_dsw(a, i, c);
        i = c;
    }
}
static void ra_dsort(unsigned short *a, long n)
{
    for (long i = n / 2 - 1; i >= 0; i--) ra_ddown(a, n, i);
    for (long i = n - 1; i > 0; i--) { ra_dsw(a, 0, i); ra_ddown(a, i, 0); }
}
/* per-vreg copy-pair lists (head = pair+1, 0 = none), built once per function in ra_scan. */
static int *ra_cph, *ra_cnx;

static void *ra_new(size_t bytes)
{
    void *p = xcalloc(1, bytes ? bytes : 1);
    if (ra_np >= RA_MAXALLOC)
        fatal("internal error: ra: too many allocations");
    ra_ptr[ra_np] = p;
    ra_sz[ra_np] = (long)bytes;
    ra_np++;
    ra_cur += (long)bytes;
    if (ra_cur > ra_peak)
        ra_peak = ra_cur;
    return p;
}

static void ra_freeall(void)
{
    for (int i = 0; i < ra_np; i++)
        free(ra_ptr[i]);
    ra_np = 0;
    ra_cur = 0;
    ra_mat = NULL;
    ra_pairs = NULL;
    ra_adj = ra_ado = NULL;
    ra_npr = ra_cpr = 0;
    ra_pr_idx = -1;
    ra_ecount = 0; ra_p16 = NULL; ra_fcur = NULL;
    ra_cph = ra_cnx = NULL;
}

/* an adjacency entry; the packed pair path stores 16-bit nodes */
#define ra_adjv(p) (ra_p16 ? (int)ra_p16[p] : ra_adj[p])

/* the vreg role of an operand: 1 reads, 2 writes, 0 neither */
static int vreg_role(MOp op, int k)
{
    MRole r = mops[op].role[k];
    if (r == MR_READ || r == MR_SRC)
        return 1;
    if (r == MR_WRITE)
        return 2;
    if (r == MR_COPY)
        return (op == M_COPY && k == 1) ? 1 : 2;
    return 0;
}

/* the home forms, where [fK] names vK's home: M_COPY [fK] x writes vK, M_COPY
 * x [fK] reads it, M_READ [fK] reads it, M_ARG/M_ARGADDR [fK] write it; any
 * other frame operand names an IR slot: 0, ignore it */
static int home_role(MOp op, int k)
{
    if (op == M_COPY)
        return k == 0 ? 2 : 1;
    if (op == M_ARG || op == M_ARGADDR)
        return k == 0 ? 2 : 0;
    if (op == M_READ && k == 0)
        return 1;
    return 0;
}

/* rule 2: the reads and writes of one instruction as node numbers, reads
 * before writes (out: reads out[0..*nrd), then writes ~node), by role and
 * the opcode table's implicit reads/writes; the buffer holds n_op + 32.
 * drop: this instruction is the M_RET whose implicit reads ret_rd_ok
 * allowed to go (M_RET's implicit reads of r1/r2 -- the value the
 * return copy just wrote, or, in a void function, undefined garbage -- made
 * both pregs live in every block flowing to the epilogue, so R_DrawSpan's
 * step could not take the loop's free r2 and was reloaded per pixel) */
static void inst_nodes(MInst *in, int nv, int drop, int *out, int *nrd, int *nout)
{
    int n = 0, w[40], nw = 0;
    for (int k = 0; k < in->n_op; k++) {
        MOperand *o = &in->o[k];
        int role = 0, node = o->v;
        if (o->kind == MO_VREG)
            role = vreg_role(in->op, k);
        else if (o->kind == MO_FRAME)
            role = home_role(in->op, k);
        else if (o->kind == MO_PREG) {
            MRole r = mops[in->op].role[k];
            role = (r == MR_READ || r == MR_SRC) ? 1 : (r == MR_WRITE) ? 2
                 : (r == MR_COPY) ? (k == 1 ? 1 : 2) : 0;
            node = nv + o->v;
        }
        if (role == 1)
            out[n++] = node;
        else if (role == 2)
            w[nw++] = ~node;
    }
    /* M_RET's implicit reads (r1, r2, the result registers) do not make
     * those pregs live: the value read is what the return copy just
     * wrote (its own write already interferes), or, in a void function,
     * there is no copy and nothing defines the register -- treating the
     * read as live made r1/r2 live in every block flowing to the
     * epilogue (R_DrawSpan's step could not take the loop's free
     * r2 and was reloaded from the frame every pixel).
     * the masks are walked by their set bits, not all 16 positions. */
    {
        unsigned rm = (in->op != M_RET || !drop) ? mops[in->op].imp_reads : 0;
        unsigned wm = mops[in->op].imp_writes;
        while (rm) {
            out[n++] = nv + ctz32(rm);
            rm &= rm - 1;
        }
        while (wm) {
            w[nw++] = ~(nv + ctz32(wm));
            wm &= wm - 1;
        }
    }
    for (int j = 0; j < nw; j++)
        out[n++] = w[j];
    *nrd = n - nw;
    *nout = n;
}

/* a node may take an edge: a vreg, or r1-r11 (r0, r12-r15 get none).
 * a macro -- the model does not inline statics. */
#define ra_node_ok(x) ((x) < ra_nv || ((x) > ra_nv && (x) <= ra_nv + 11))

static void ra_add_edge(int i, int j)
{
    if (i > j) {
        int t = i;
        i = j;
        j = t;
    }
    if (!ra_node_ok(i) || !ra_node_ok(j))
        return;
    if (ra_use_mat) {
        long b = (long)i * (ra_N - 1) - (long)i * (i - 1) / 2 + (j - i - 1);
        ra_mat[b >> 5] |= 1u << (b & 31);
        return;
    }
    if (ra_ecount) { /* counting pass, then the packed fill */
        if (ra_ecount == 1)
            ra_ado[i]++, ra_ado[j]++;
        else {
            ra_p16[ra_ado[i] + ra_fcur[i]++] = (unsigned short)j;
            ra_p16[ra_ado[j] + ra_fcur[j]++] = (unsigned short)i;
        }
        return;
    }
    if (ra_npr == ra_cpr) { /* grow the pair list */
        size_t nb2 = (size_t)(ra_cpr = ra_cpr ? ra_cpr * 2 : 64) * 2 * sizeof(int);
        int *np = realloc(ra_pairs, nb2);
        if (!np || (ra_pr_idx < 0 && ra_np >= RA_MAXALLOC))
            fatal("out of memory");
        if (ra_pr_idx < 0) {
            ra_ptr[ra_np] = np;
            ra_sz[ra_np] = 0;
            ra_np++;
            ra_pr_idx = ra_np - 1;
        } else
            ra_cur -= ra_sz[ra_pr_idx];
        ra_ptr[ra_pr_idx] = np;
        ra_sz[ra_pr_idx] = (long)nb2;
        ra_cur += (long)nb2;
        if (ra_cur > ra_peak)
            ra_peak = ra_cur;
        ra_pairs = np;
    }
    ra_pairs[ra_npr * 2] = i;
    ra_pairs[ra_npr * 2 + 1] = j;
    ra_npr++;
}


/* heap-sort the interference pairs by (i, j), in place. libc qsort is a
 * bottom-up merge that copies every element through memmove and calls the
 * comparator through a pointer, both costly on the model. (i, j) is a total
 * order, so the sorted list -- and the dedup and adjacency build over it --
 * are unchanged. */
static int ra_plt(const int *a, long x, long y)
{
    return a[2 * x] != a[2 * y] ? a[2 * x] < a[2 * y] : a[2 * x + 1] < a[2 * y + 1];
}

static void ra_pswap(int *a, long x, long y)
{
    int t;
    if (x == y)
        return;
    t = a[2 * x]; a[2 * x] = a[2 * y]; a[2 * y] = t;
    t = a[2 * x + 1]; a[2 * x + 1] = a[2 * y + 1]; a[2 * y + 1] = t;
}

static void ra_down(int *a, long n, long i)
{
    long c;
    for (;;) {
        c = 2 * i + 1;
        if (c >= n)
            break;
        if (c + 1 < n && ra_plt(a, c, c + 1))
            c++;
        if (!ra_plt(a, i, c))
            break;
        ra_pswap(a, i, c);
        i = c;
    }
}

/* sorting the pair list by comparison cost 5% of the model here (a
 * heap sort over ~240k pairs). Both fields are below 2^22, so four stable
 * 11-bit passes -- b's two digits first, then a's, least significant first
 * -- give the same (a, b) order as the comparison sort; ra_psort stays for
 * larger node numbers. */
static void ra_rsort(long n)
{
    int cnt[2048];
    int *tmp = malloc((size_t)(n ? n : 1) * 2 * sizeof(int));
    if (!tmp)
        fatal("out of memory");
    int *src = ra_pairs, *dst = tmp;
    for (int step = 0; step < 4; step++) {
        int f = 1 - (step >> 1), s = (step & 1) * 11;
        memset(cnt, 0, sizeof cnt);
        for (long p = 0; p < n; p++)
            cnt[(src[2 * p + f] >> s) & 2047]++;
        int sum = 0;
        for (int d = 0; d < 2048; d++) {
            int c = cnt[d];
            cnt[d] = sum;
            sum += c;
        }
        for (long p = 0; p < n; p++) {
            int k = cnt[(src[2 * p + f] >> s) & 2047]++;
            dst[2 * k] = src[2 * p];
            dst[2 * k + 1] = src[2 * p + 1];
        }
        int *t = src;
        src = dst;
        dst = t;
    }
    if (src != ra_pairs)
        memcpy(ra_pairs, src, (size_t)n * 2 * sizeof(int));
    free(tmp);
}

static int ra_cmpi(const void *a, const void *b)
{
    int x = *(const int *)a, y = *(const int *)b;
    return x < y ? -1 : x > y;
}

static void ra_psort(int *a, long n)
{
    long i;
    for (i = n / 2 - 1; i >= 0; i--)
        ra_down(a, n, i);
    for (i = n - 1; i > 0; i--) {
        ra_pswap(a, 0, i);
        ra_down(a, i, 0);
    }
}

/* live_out or live_in <- acc: copy when it differs, 1 when it changed */
static int ra_set_bv(unsigned *acc, unsigned *dst, int nwords)
{
    size_t n = (size_t)nwords * sizeof(unsigned);
    if (memcmp(acc, dst, n)) {
        memcpy(dst, acc, n);
        return 1;
    }
    return 0;
}

/* does an instruction end its block: jump, m_br, m_ret, or one of the
 * pseudos m_breq .. m_brleu */
static int ends_branch(MOp op)
{
    return op == M_JUMP || op == M_RET || op == M_BR ||
           (op >= M_BREQ && op <= M_BRLEU);
}

static int block_index(MBlock *b)
{
    return b ? b->bidx : -1; /* ra_build numbered the blocks before any lookup */
}

static unsigned *ra_calllive; /* the vregs live across a call (rule 5) */
static unsigned *ra_lout;     /* each block's live-out (the rewrite's scratch picks) */
static int ra_nw;             /* words per bitvector */
static int *ra_cidx, *ra_cand; /* node <-> compact liveness-bit index */
static int ra_loop;           /* the function has a loop (a backward edge) */

/* whether the M_RET at rev[t] may drop its implicit reads (r1, r2,
 * the result registers): scan the block back from the ret for a write to
 * r1 or r2 -- a value-returning function's result copy sits before it --
 * stopping at a call, which clobbers both: a write found (or a call) means
 * the reads stay, so only a void-like ret drops them */
static int ret_rd_ok(MInst **rev, int t, int lo)
{
    for (int g = t - 1; g >= lo; g--) {
        MInst *p = rev[g];
        if (p->op == M_CALL)
            break;
        for (int k = 0; k < mops[p->op].n_op; k++) {
            if (p->o[k].kind != MO_PREG || (p->o[k].v != 1 && p->o[k].v != 2))
                continue;
            MRole r = mops[p->op].role[k];
            if (r == MR_WRITE || (r == MR_COPY && k == 0))
                return 0;
        }
    }
    return 1;
}

/* the matrix's next set bit at or after b below row end; row end if none */
static long mat_next(long b, long end) {
    while (b < end) {
        unsigned x = ra_mat[b >> 5] >> (b & 31);
        if (end - b < 32)
            x &= (1u << (end - b)) - 1;
        if (x)
            return b + ctz32(x);
        b = (b & ~31L) + 32;
    }
    return end;
}

static void ra_build(MFunc *f)
{
    ra_peak = 0;
    int nv = f->nvregs, N = nv + 16, nwords = (N + 31) / 32, nb = 0, ninst = 0;
    for (MBlock *b = f->first; b; b = b->next) {
        nb++;
        for (MInst *in = b->first; in; in = in->next)
            ninst++;
    }
    MBlock **blk = ra_new((size_t)nb * sizeof(MBlock *));
    int i = 0;
    for (MBlock *b = f->first; b; b = b->next)
        blk[i++] = b, b->bidx = i - 1; /* block_index is O(1) from here on */

    /* rule 1: successors, the block operands in order, then the next block
     * unless the last instruction is jump, m_br, m_ret or it is listed */
    int **succ = ra_new((size_t)nb * sizeof(int *));
    int *nsucc = ra_new((size_t)nb * sizeof(int));
    /* the rows used to be one dense nb x (nb+1) grid (one alloc,
     * not one per block) -- 363 KB for a 301-block function, more than the
     * model's largest free run (it OOMed on exactly that). Count each row's
     * true capacity first (its block operands plus the fallthrough), then one
     * flat alloc of the total; the fill below dedups within each row, so
     * nsucc stays within capacity. */
    int *soff = ra_new((size_t)(nb + 1) * sizeof(int));
    long tot = 0;
    for (i = 0; i < nb; i++) {
        soff[i] = (int)tot;
        MInst *last = NULL;
        for (MInst *in = blk[i]->first; in; in = in->next) {
            last = in;
            for (int k = 0; k < in->n_op; k++)
                if (in->o[k].kind == MO_BLOCK)
                    tot++;
        }
        if (i + 1 < nb && (!last || !ends_branch(last->op)))
            tot++;
    }
    soff[nb] = (int)tot;
    int *sflat = ra_new((size_t)(tot ? tot : 1) * sizeof(int));
    for (i = 0; i < nb; i++) {
        succ[i] = sflat + soff[i];
        MInst *last = NULL; /* the fill walk also finds the last inst */
        for (MInst *in = blk[i]->first; in; in = in->next) {
            last = in;
            for (int k = 0; k < in->n_op; k++)
                if (in->o[k].kind == MO_BLOCK) {
                    int s = block_index(in->o[k].blk), dup = 0;
                    for (int j = 0; s >= 0 && j < nsucc[i]; j++)
                        if (succ[i][j] == s)
                            dup = 1;
                    if (s >= 0 && !dup)
                        succ[i][nsucc[i]++] = s;
                }
        }
        int fall = i + 1 < nb && (!last || !ends_branch(last->op)), dup = 0;
        for (int j = 0; fall && j < nsucc[i]; j++)
            if (succ[i][j] == i + 1)
                dup = 1;
        if (fall && !dup)
            succ[i][nsucc[i]++] = i + 1;
    }

    /* rule 2: the instructions in order, with the blocks' offsets into it
     * (rules 3 and 4 walk them backwards) */
    int *boff = ra_new((size_t)(nb + 1) * sizeof(int));
    MInst **insts = ra_new((size_t)(ninst ? ninst : 1) * sizeof(MInst *));
    int buf[40], nrd, ntot;
    i = 0;
    for (int bi = 0; bi < nb; bi++) {
        boff[bi] = i;
        for (MInst *in = blk[bi]->first; in; in = in->next, i++) {
            insts[i] = in;
        }
    }
    boff[nb] = i;

    /* M_RET's implicit reads are dropped only when the function has a
     * loop (a backward edge) and the ret is not preceded in its block by a
     * write to r1/r2: then a void function's loop keeps its values in the
     * registers (R_DrawSpan's step), while every other function keeps the
     * coloring the original rule gave it */
    ra_loop = 0; /* a loop exists when a block reaches its own successor again (the layout
                  * is not topological); one white/gray/black DFS finds the back edges */
    if (nb) {
        unsigned char *col = ra_new((size_t)nb);
        int *stk = ra_new((size_t)nb * sizeof(int));
        int *pos = ra_new((size_t)nb * sizeof(int));
        for (i = 0; i < nb && !ra_loop; i++) {
            if (col[i])
                continue;
            int nsp = 0;
            col[i] = 1, stk[nsp] = i, pos[nsp] = 0, nsp = 1;
            while (nsp && !ra_loop) {
                int b = stk[nsp - 1];
                if (pos[nsp - 1] < nsucc[b]) {
                    int s = succ[b][pos[nsp - 1]++];
                    if (col[s] == 1) /* back edge: a cycle through b */
                        ra_loop = 1;
                    else if (col[s] == 0)
                        col[s] = 1, stk[nsp] = s, pos[nsp] = 0, nsp++;
                } else {
                    col[b] = 2;
                    nsp--;
                }
            }
        }
    }
    unsigned char *retok = ra_new((size_t)(ninst ? ninst : 1));
    for (int bi = 0; bi < nb; bi++)
        for (int gi = boff[bi]; gi < boff[bi + 1]; gi++)
            if (insts[gi]->op == M_RET)
                retok[gi] = ra_loop && ret_rd_ok(insts, gi, boff[bi]);

    /* the liveness vectors covered all nv+16 nodes, but a node never
     * read is never live in them, so they cover just the read nodes. */
    int *rblk = xcalloc((size_t)(N + 1), sizeof(int));
    for (i = 0; i <= N; i++) rblk[i] = -1;
    for (int bi = 0; bi < nb; bi++)
        for (int gi = boff[bi]; gi < boff[bi + 1]; gi++) {
            inst_nodes(insts[gi], nv, retok[gi], buf, &nrd, &ntot);
            for (int j = 0; j < nrd; j++)
                if (rblk[buf[j]] < 0)
                    rblk[buf[j]] = bi;
        }
    int *cand = ra_new((size_t)(N + 1) * sizeof(int));
    int *cidx = ra_new((size_t)(N + 1) * sizeof(int));
    int M = 0;
    for (i = 0; i <= N; i++)
        if (rblk[i] >= 0) {
            cidx[i] = M;
            cand[M++] = i;
        } else
            cidx[i] = -1;
    free(rblk);
    nwords = (M + 31) / 32;

    /* rule 3: liveness to a fixpoint: live_out(B) the union of its
     * successors' live-in; live_in the reads before any write plus the rest.
     * a worklist, not a rescan of every block while anything changed
     * (7 passes over 727 blocks for a big function): every block starts on the
     * list, and a block whose live-in changes re-enqueues only its
     * predecessors. The equations are monotone, so the fixpoint reached is
     * the same one -- the output is unchanged. */
    int *poff = ra_new((size_t)(nb + 1) * sizeof(int));
    int *npred = ra_new((size_t)(nb ? nb : 1) * sizeof(int));
    int *pflat;
    {
        int *pcnt = ra_new((size_t)(nb ? nb : 1) * sizeof(int));
        for (i = 0; i < nb; i++)
            for (int j = 0; j < nsucc[i]; j++)
                pcnt[succ[i][j]]++;
        for (i = 0; i < nb; i++)
            poff[i + 1] = poff[i] + pcnt[i];
        pflat = ra_new((size_t)(tot ? tot : 1) * sizeof(int));
        int *pos = ra_new((size_t)(nb ? nb : 1) * sizeof(int));
        memcpy(pos, poff, (size_t)nb * sizeof(int));
        for (i = 0; i < nb; i++)
            for (int j = 0; j < nsucc[i]; j++)
                pflat[pos[succ[i][j]]++] = i;
        for (i = 0; i < nb; i++) { /* dedup each predecessor row in place */
            int w = poff[i];
            for (int r = poff[i]; r < poff[i + 1]; r++) {
                int dup = 0;
                for (int t = poff[i]; t < w; t++)
                    if (pflat[t] == pflat[r]) {
                        dup = 1;
                        break;
                    }
                if (!dup)
                    pflat[w++] = pflat[r];
            }
            npred[i] = w - poff[i];
        }
    }
    unsigned *live_in = ra_new((size_t)nb * nwords * sizeof(unsigned));
    unsigned *live_out = ra_new((size_t)nb * nwords * sizeof(unsigned));
    unsigned *acc = ra_new((size_t)nwords * sizeof(unsigned));
    int *wl = ra_new((size_t)(nb ? nb : 1) * sizeof(int));
    unsigned char *inwl = ra_new((size_t)(nb ? nb : 1));
    int nwl = 0;
    for (int bi = 0; bi < nb; bi++)
        wl[nwl++] = bi, inwl[bi] = 1;
    while (nwl) {
        int bi = wl[--nwl];
        inwl[bi] = 0;
        memset(acc, 0, (size_t)nwords * sizeof(unsigned));
        for (int j = 0; j < nsucc[bi]; j++) {
            const unsigned *s = live_in + (size_t)succ[bi][j] * nwords;
            for (int w = 0; w < nwords; w++)
                acc[w] |= s[w];
        }
        int ch = ra_set_bv(acc, live_out + (size_t)bi * nwords, nwords);
        memcpy(acc, live_out + (size_t)bi * nwords, (size_t)nwords * sizeof(unsigned));
        for (int gi = boff[bi + 1] - 1; gi >= boff[bi]; gi--) {
            inst_nodes(insts[gi], nv, retok[gi], buf, &nrd, &ntot);
            for (int j = nrd; j < ntot; j++) {
                int c = cidx[~buf[j]];
                if (c >= 0) acc[c >> 5] &= ~(1u << (c & 31));
            }
            for (int j = 0; j < nrd; j++) {
                int c = cidx[buf[j]];
                if (c >= 0) acc[c >> 5] |= 1u << (c & 31);
            }
        }
        ch |= ra_set_bv(acc, live_in + (size_t)bi * nwords, nwords);
        if (ch)
            for (int j = 0; j < npred[bi]; j++) {
                int p = pflat[poff[bi] + j];
                if (!inwl[p])
                    wl[nwl++] = p, inwl[p] = 1;
            }
    }

    ra_lout = live_out; /* the rewrite walks liveness again, per instruction */
    ra_nw = nwords;
    ra_cidx = cidx; /* the rewrite's vectors are compacted too */
    ra_cand = cand;

    /* maxlive: the most vregs live at one point (at a block's live_in or out) */
    int maxlive = 0;
    for (int bi = 0; bi < nb; bi++)
        for (int vec = 0; vec < 2; vec++) {
            const unsigned *lv = vec ? live_out + (size_t)bi * nwords
                                     : live_in + (size_t)bi * nwords;
            int c = 0;
            for (int w = 0; w < nwords; w++)
                for (unsigned x = lv[w]; x; x &= x - 1)
                    if (cand[w * 32 + ctz32(x)] < nv)
                        c++;
            if (c > maxlive)
                maxlive = c;
        }

    /* rule 4: backwards from live-out, each written node against each live
     * node, except an M_COPY's source when dest and source are both vregs */
    unsigned *cur = ra_new((size_t)nwords * sizeof(unsigned));
    long *moff = ra_new((size_t)(N + 1) * sizeof(long)); /* row bases: index is one add */
    ra_nv = nv;
    ra_N = N;
    for (i = 0; i <= N; i++)
        moff[i] = (long)i * (N - 1) - (long)i * (i - 1) / 2;
    ra_calllive = ra_new((size_t)(nv + 31) / 32 * sizeof(unsigned));
    long tri = (long)N * (N - 1) / 2;
    ra_use_mat = tri <= 64L * 1024 * 8;
    ra_mat = ra_use_mat ? ra_new(((size_t)tri + 31) / 8 + 1) : NULL;
    int *livv = ra_new(((size_t)nv + 12) * sizeof(int)); /* live nodes of one instruction */
    int npass = (ra_use_mat || N > 65536) ? 1 : 2;
    ra_ecount = npass == 2 ? 1 : 0;
    if (npass == 2) ra_ado = ra_new((size_t)(N + 1) * sizeof(int));
    for (int pass = 0; pass < npass; pass++) {
        if (pass == 1) { /* counts to row offsets, then the fill */
            long sum = 0;
            for (i = 0; i < N; i++) { int c = ra_ado[i]; ra_ado[i] = (int)sum; sum += c; }
            /* the row offsets are ints; a graph with more edges than that
             * cannot be built, and writing the offsets anyway wrapped them. */
            if (sum > INT_MAX)
                fatal("%s: the register graph has %ld edges, more than %d; split the function",
                      f->name, sum, (int)INT_MAX);
            ra_ado[N] = (int)sum;
            ra_fcur = ra_new((size_t)(N ? N : 1) * sizeof(int));
            ra_p16 = ra_new(((size_t)sum ? (size_t)sum : 1) * sizeof(unsigned short));
            ra_ecount = 2;
        }
    for (int bi = 0; bi < nb; bi++) {
        memcpy(cur, live_out + (size_t)bi * nwords, (size_t)nwords * sizeof(unsigned));
        for (int gi = boff[bi + 1] - 1; gi >= boff[bi]; gi--) {
            MInst *in = insts[gi];
            inst_nodes(in, nv, retok[gi], buf, &nrd, &ntot);
            int nliv = 0; /* cur after the previous instruction's updates */
            for (int w = 0; w < nwords; w++)
                for (unsigned x = cur[w]; x; x &= x - 1) {
                    int L = cand[w * 32 + ctz32(x)];
                    if (ra_node_ok(L))
                        livv[nliv++] = L;
                }
            int cw = mops[in->op].imp_writes & 0xFE; /* rule 5 */
            if (cw)
                for (int t = 0; t < nliv; t++) { /* the matrix edge set
                     * inlined -- a call per pair cost more than the update */
                    int L = livv[t];
                    if (L >= nv)
                        continue;
                    ra_calllive[L >> 5] |= 1u << (L & 31);
                    long base = moff[L] + (nv - L - 1);
                    for (int r = 1; r <= 7; r++) /* a live vreg never sits
                         * in a register the callee clobbers (rule 5) */
                        if (cw >> r & 1) {
                            if (ra_use_mat)
                                ra_mat[(base + r) >> 5] |= 1u << ((base + r) & 31);
                            else
                                ra_add_edge(L, nv + r);
                        }
                }
            int cd = -1, cs = -1; /* the M_COPY's destination and source */
            if (in->op == M_COPY && in->n_op >= 1 &&
                (in->o[0].kind == MO_VREG || in->o[0].kind == MO_FRAME))
                cd = in->o[0].v;
            if (in->op == M_COPY && in->n_op > 1 && in->o[1].kind == MO_VREG)
                cs = in->o[1].v;
            for (int a = nrd; a < ntot; a++) { /* the writes against live;
                 * the matrix edge set inlined, a call per pair cost more */
                int D = ~buf[a];
                if (!ra_node_ok(D))
                    continue;
                for (int t = 0; t < nliv; t++) {
                    int L = livv[t];
                    if (L == D || (L == cs && D == cd))
                        continue;
                    if (ra_use_mat) {
                        int lo = D < L ? D : L, hi = D < L ? L : D;
                        long b = moff[lo] + (hi - lo - 1);
                        ra_mat[b >> 5] |= 1u << (b & 31);
                    } else
                        ra_add_edge(D, L);
                }
            }
            for (int a = nrd; a < ntot; a++) {
                int c = cidx[~buf[a]];
                if (c >= 0)
                    cur[c >> 5] &= ~(1u << (c & 31));
            }
            for (int a = 0; a < nrd; a++) {
                int c = cidx[buf[a]];
                if (c >= 0)
                    cur[c >> 5] |= 1u << (c & 31);
            }
        }
    }

    }
    ra_ecount = 0; /* the passes are done */

    /* the adjacency lists beside the matrix (rule 1), sorted per node */
    if (!ra_ado)
        ra_ado = ra_new((size_t)(N + 1) * sizeof(int));
    long E = 0;
    if (ra_use_mat) { /* scan the matrix's set bits, not every pair */
        for (int i = 0; i <= N; i++)
            ra_ado[i] = 0;
        for (int i = 0; i < N; i++) /* rows a word at a time; sparse */
            for (long g = moff[i], row1 = moff[i + 1]; g < row1; ) {
                long b = mat_next(g, row1);
                if (b >= row1)
                    break;
                int j = i + 1 + (int)(b - moff[i]); /* the edge (i, j) */
                ra_ado[i + 1]++;
                ra_ado[j + 1]++;
                g = b + 1;
            }
        for (int i = 0; i < N; i++)
            ra_ado[i + 1] += ra_ado[i];
        long total = ra_ado[N];
        ra_adj = ra_new((size_t)(total ? total : 1) * sizeof(int));
        int *fill = ra_new((size_t)(N ? N : 1) * sizeof(int));
        for (int i = 0; i < N; i++)
            fill[i] = 0;
        for (int i = 0; i < N; i++) /* as the counting pass, word at a time */
            for (long g = moff[i], row1 = moff[i + 1]; g < row1; ) {
                long b = mat_next(g, row1);
                if (b >= row1)
                    break;
                int j = i + 1 + (int)(b - moff[i]);
                ra_adj[ra_ado[i] + fill[i]++] = j;
                ra_adj[ra_ado[j] + fill[j]++] = i;
                g = b + 1;
            }
        for (int i = 0; i < N; i++) { /* two ascending runs: insertion sort, O(n). */
            int a0 = ra_ado[i], a1 = ra_ado[i + 1];
            if (a1 - a0 <= 32)
                for (int t = a0 + 1; t < a1; t++) {
                    int v = ra_adj[t], k = t - 1;
                    while (k >= a0 && ra_adj[k] > v) {
                        ra_adj[k + 1] = ra_adj[k];
                        k--;
                    }
                    ra_adj[k + 1] = v;
                }
            else if (a1 > a0)
                qsort(ra_adj + a0, (size_t)(a1 - a0), sizeof(int), ra_cmpi);
        }
        E = total / 2;
    } else if (ra_p16) { /* sort each row, dedup in place, compact */
        long wr = 0;
        for (i = 0; i < N; i++) {
            long a0 = ra_ado[i], n = ra_fcur[i], last = -1, w0 = wr;
            ra_dsort(ra_p16 + a0, n);
            for (long u = 0; u < n; u++) {
                int v = ra_p16[a0 + u];
                if (v != last) {
                    ra_p16[wr++] = (unsigned short)v;
                    last = v;
                }
            }
            ra_ado[i] = (int)w0;
        }
        ra_ado[N] = (int)wr;
        E = wr / 2;
    } else { /* the pair list: sort it, drop the duplicates */
        if (ra_npr) {
            if (ra_N < (1 << 22))
                ra_rsort(ra_npr);
            else
                ra_psort(ra_pairs, ra_npr);
        }
        long m = 0;
        for (long p = 0; p < ra_npr; p++)
            if (m == 0 || ra_pairs[2 * p] != ra_pairs[2 * m - 2] ||
                ra_pairs[2 * p + 1] != ra_pairs[2 * m - 1]) {
                ra_pairs[2 * m] = ra_pairs[2 * p];
                ra_pairs[2 * m + 1] = ra_pairs[2 * p + 1];
                m++;
            }
        ra_npr = m;
        E = m;
        for (int i = 0; i <= N; i++)
            ra_ado[i] = 0;
        for (long p = 0; p < ra_npr; p++) {
            ra_ado[ra_pairs[2 * p] + 1]++;
            ra_ado[ra_pairs[2 * p + 1] + 1]++;
        }
        for (int i = 0; i < N; i++)
            ra_ado[i + 1] += ra_ado[i];
        if (ra_ado[N] > INT_MAX) /* the offsets are ints, as above */
            fatal("%s: the register graph has %ld edges, more than %d; split the function",
                  f->name, (long)ra_ado[N], (int)INT_MAX);
        int *fill = ra_new((size_t)N * sizeof(int));
        ra_adj = ra_new((size_t)(E ? E * 2 : 1) * sizeof(int));
        for (long p = 0; p < ra_npr; p++) {
            int a = ra_pairs[2 * p], b = ra_pairs[2 * p + 1];
            ra_adj[ra_ado[a] + fill[a]++] = b;
            ra_adj[ra_ado[b] + fill[b]++] = a;
        }
    }

}

/* rule 6's rewrite, step 1: every vreg spills -- each read
 * loads its home into r1-r7 before, each write computes in r3 and stores
 * after (as ralloc.c's trivial allocator, whose records --ra-check reads);
 * a vreg-vreg copy goes through r1; the home forms stay (rule 1). */
static MInst *ra_load(MList *c, int v, int r)
{
    MInst *i = mlist_inst3(c, M_READ, mop_frame(v, 0), mop_preg(14), mop_preg(r));
    i->rec = rec_new(RC_LOAD);
    return i;
}

static void ra_store(MList *c, int v, int val, int r)
{
    MInst *i = mlist_inst3(c, M_WRITE, mop_frame(v, 0), mop_preg(14), mop_preg(r));
    REC *rc = rec_new(RC_STORE);
    rc->val = val;
    i->rec = rc;
}

/* ---- rule 5's colouring, rule 7's spilling, rule 6's
 * rewrite. A spilled vreg keeps its home: each read loads it into a free
 * scratch r1-r11 before, each write computes in a scratch and stores after
 * (as ralloc.c's trivial allocator, whose records --ra-check reads). A
 * coloured vreg lives in its register; its home forms become register copies
 * (rule 6). Rule 8 deletes a copy whose two sides land on one register.
 * The rewrite leaves no vregs, so rule 6's rebuild loop converges at once. */

static int *ra_col;     /* v -> its register; 0 = spilled, keeps its home */
static int *ra_fixed;   /* vregs M_ARG/M_ARGADDR name keep their home (rule 1) */
static int ra_var;      /* the function is variadic: M_ARG's word a is at fp+4a */
static int *ra_used811; /* the r8-r11 the function already uses (rule 5) */
static MInst **ra_rev; /* the rewrite's arrays, allocated once per
 * function: ra_rewrite runs per block, and a 600-block generated function
 * exhausted the 2048-slot arena with three allocations per block */
static MList *ra_units;
static unsigned *ra_rcur;
static int ra_rwfail; /* set when the rewrite finds no scratch register */
static int *ra_cpa, *ra_cpb; /* the M_COPY vreg-vreg pairs (rule 5's first pick) */
static int ra_ncpar;

/* rule 1's scan: the vregs M_ARG/M_ARGADDR name, the r8-r11 in use, the copy
 * partners */
static void ra_scan(MFunc *f)
{
    ra_ncpar = 0;
    int ncp = 0;
    for (MBlock *b = f->first; b; b = b->next)
        for (MInst *i = b->first; i; i = i->next)
            if (i->op == M_COPY && i->n_op == 2 &&
                i->o[0].kind == MO_VREG && i->o[1].kind == MO_VREG)
                ncp++;
    ra_fixed = ra_new((size_t)(ra_nv ? ra_nv : 1) * sizeof(int));
    ra_used811 = ra_new(16 * sizeof(int));
    ra_cpa = ra_new((size_t)(ncp ? ncp : 1) * sizeof(int));
    ra_cpb = ra_new((size_t)(ncp ? ncp : 1) * sizeof(int));
    for (MBlock *b = f->first; b; b = b->next)
        for (MInst *i = b->first; i; i = i->next) {
            if ((i->op == M_ARG || i->op == M_ARGADDR) && i->n_op >= 1 &&
                i->o[0].kind == MO_FRAME && i->o[0].v < f->nvregs)
                ra_fixed[i->o[0].v] = 1;
            if (i->op == M_COPY && i->n_op == 2 &&
                i->o[0].kind == MO_VREG && i->o[1].kind == MO_VREG) {
                ra_cpa[ra_ncpar] = i->o[0].v;
                ra_cpb[ra_ncpar++] = i->o[1].v;
            }
            for (int k = 0; k < mops[i->op].n_op; k++)
                if (i->o[k].kind == MO_PREG && i->o[k].v >= 8 && i->o[k].v <= 11)
                    ra_used811[i->o[k].v] = 1;
        }
    ra_cph = ra_new((size_t)(ra_nv ? ra_nv : 1) * sizeof(int));
    ra_cnx = ra_new((size_t)(ra_ncpar ? 2 * ra_ncpar : 1) * sizeof(int));
    for (int p = ra_ncpar - 1; p >= 0; p--) { /* back to front: lists end up in pair order */
        ra_cnx[p] = ra_cph[ra_cpa[p]]; ra_cph[ra_cpa[p]] = p + 1;
        ra_cnx[ra_ncpar + p] = ra_cph[ra_cpb[p]]; ra_cph[ra_cpb[p]] = p + 1;
    }
}

/* rule 5's simplify: lowest degree below 11, else cost-over-degree */
/* one cross-product per compare (the macro computed each twice, and
 * b32cc does not CSE across the tests); int arithmetic keeps the old wrap. */
/* the heap is indexed -- slot i holds vreg hp[i] and the keys live in
 * ka/kn/kd at the vreg, so the compare goes through hp first. The order:
 * phase, cross product, then the vreg. */
static int hless(const int *hp, const int *ka, const int *kn, const int *kd, int i, int j)
{
    int a = hp[i], b = hp[j];
    if (ka[a] != ka[b])
        return ka[a] < ka[b];
    int p = kn[a] * kd[b], q = kn[b] * kd[a];
    return p != q ? p < q : a < b;
}

static int ra_simplify(int *removed, int *stack, int *weight, int k)
{
    int n = 0;
    int *deg = ra_new((size_t)(ra_nv ? ra_nv : 1) * sizeof(int));
    for (int v = 0; v < ra_nv; v++) {
        int d = 0;
        for (int p = ra_ado[v]; p < ra_ado[v + 1]; p++)
            if (!(ra_adjv(p) < ra_nv && removed[ra_adjv(p)]))
                d++;
        deg[v] = d;
    }
    /* an indexed min-heap -- one slot per vreg (pos[v] the slot, 0 when
     * out), decrease-key instead of lazy pushes whose stale copies the
     * top would have to drop and sift again. A degree drop moves a
     * node's tuple (phase, num, den) down componentwise, so the sift is up;
     * the removal order is the comparator's total order either way. */
    int hn = 0;
    int *hp = xcalloc((size_t)(ra_nv + 1), sizeof *hp);
    int *pos = xcalloc((size_t)(ra_nv + 1), sizeof *pos);
    int *hka = xcalloc((size_t)(ra_nv + 1), sizeof *hka);
    int *hkn = xcalloc((size_t)(ra_nv + 1), sizeof *hkn);
    int *hkd = xcalloc((size_t)(ra_nv + 1), sizeof *hkd);
#define HLESS(i, j) hless(hp, hka, hkn, hkd, (i), (j))
#define HSWP(i, j) do { int a = hp[i], b = hp[j]; hp[i] = b; hp[j] = a; pos[a] = j; pos[b] = i; } while (0)
#define HKEY(u) do { int dg = deg[u]; hka[u] = dg < k ? 0 : 1; hkn[u] = dg < k ? dg : weight[u]; hkd[u] = dg < k ? 1 : dg; } while (0)
#define HSIFT(i, up) do { int i_ = (i); for (;;) { int j = i_; if (up) { if (i_ > 1 && HLESS(i_, i_ / 2)) j = i_ / 2; else break; } else if (2 * i_ <= hn) { j = 2 * i_; if (j < hn && HLESS(j + 1, j)) j++; if (!HLESS(j, i_)) break; } else break; HSWP(i_, j); i_ = j; } } while (0)
#define HPUSH(u) do { int i_ = ++hn; hp[i_] = (u); pos[u] = i_; while (i_ > 1 && HLESS(i_, i_ / 2)) { HSWP(i_, i_ / 2); i_ /= 2; } } while (0)
    for (int v = 0; v < ra_nv; v++)
        if (!removed[v]) {
            HKEY(v);
            HPUSH(v);
        }
    while (hn) {
        int best = hp[1];
        removed[best] = 1;
        stack[n++] = best;
        pos[best] = 0;
        if (--hn) {
            hp[1] = hp[hn + 1];
            pos[hp[1]] = 1;
            HSIFT(1, 0);
        }
        for (int p = ra_ado[best]; p < ra_ado[best + 1]; p++)
            if (ra_adjv(p) < ra_nv && !removed[ra_adjv(p)]) {
                int u = ra_adjv(p);
                --deg[u];
                HKEY(u);
                if (pos[u]) {
                    if (pos[u] > 1 && HLESS(pos[u], pos[u] / 2))
                        HSIFT(pos[u], 1);
                    else
                        HSIFT(pos[u], 0);
                } else
                    HPUSH(u);
            }
    }
    free(hp); free(pos); free(hka); free(hkn); free(hkd);
    return n;
}

/* rule 5's select order: the copy partner's register, then a caller-saved
 * r1-r7 when the node is not live across a call, then an r8-r11 the function
 * already uses, then the lowest free */
static int ra_pick(int v, int avail, int k)
{
    for (int q = ra_cph[v] - 1; q >= 0; q = (ra_cpa[q] == v ? ra_cnx[q] : ra_cnx[ra_ncpar + q]) - 1) {
        int u = ra_cpa[q] == v ? ra_cpb[q] : ra_cpa[q];
        if (u && ra_col[u] >= 1 && ((avail >> ra_col[u]) & 1))
            return ra_col[u];
    }
    if (!((ra_calllive[v >> 5] >> (v & 31)) & 1))
        for (int r = 1; r <= 7; r++)
            if ((avail >> r) & 1)
                return r;
    for (int r = 8; r <= k; r++) /* r8-..k as today's picks */
        if (((avail >> r) & 1) && ra_used811[r])
            return r;
    for (int r = 1; r <= k; r++)
        if ((avail >> r) & 1)
            return r;
    return 0;
}

/* after colouring, give both sides of an M_COPY the same register when
 * the graph allows it (the copy's two vregs then interfere nowhere, so a
 * colour one side already has fits the other). The copy becomes a no-op that
 * ra_copy drops. Colouring order alone misses these: the partner's register
 * is taken by an interfering third vreg when the second side is coloured. */
static int ra_col_ok(int v, int c)
{
    for (int p = ra_ado[v]; p < ra_ado[v + 1]; p++) {
        int u = ra_adjv(p);
        if (u >= ra_nv) {
            if (u - ra_nv == c)
                return 0; /* a clobbered preg: the node must not hold c */
        } else if (ra_col[u] == c)
            return 0;
    }
    return 1;
}

static void ra_coalesce(void)
{
    /* One pass in pair order, but a vreg a merge has already pulled is not
     * pulled again: a vreg in two copy pairs (the trace's 165 in (165,150)
     * and (165,11)) oscillated between the two partners' colours for all
     * eight passes and ended apart -- the first merge is kept and the second
     * pair joins it only when its free side fits the merged colour. */
    char *merged = xcalloc((size_t)(ra_nv ? ra_nv : 1), 1);
    for (int p = 0; p < ra_ncpar; p++) {
        int a = ra_cpa[p], b = ra_cpb[p];
        if (ra_col[a] < 1 || ra_col[b] < 1 || ra_col[a] == ra_col[b])
            continue;
        int toa = ra_col_ok(a, ra_col[b]); /* a joins b's colour */
        int tob = ra_col_ok(b, ra_col[a]); /* b joins a's colour */
        if (merged[a] && merged[b])
            continue; /* both already in a merge: keep both, do not thrash */
        if (merged[a] && !merged[b]) {
            if (tob) {
                ra_col[b] = ra_col[a];
                merged[b] = 1;
            }
        } else if (!merged[a] && merged[b]) {
            if (toa) {
                ra_col[a] = ra_col[b];
                merged[a] = 1;
            }
        } else if (toa) {
            ra_col[a] = ra_col[b];
            merged[a] = merged[b] = 1;
        } else if (tob) {
            ra_col[b] = ra_col[a];
            merged[a] = merged[b] = 1;
        }
    }
    free(merged);
}

/* rule 7's spill cost of each vreg: loops, depths, 8^min(depth,3). */
static int *ra_weights(MFunc *f)
{
    int nb = 0, nv = f->nvregs;
    for (MBlock *b = f->first; b; b = b->next)
        nb++;
    int *weight = xcalloc((size_t)(nv ? nv : 1), sizeof(int));
    if (nb == 0)
        return weight;
    MBlock **blk = xcalloc((size_t)nb, sizeof(MBlock *));
    { int i = 0; for (MBlock *b = f->first; b; b = b->next) { blk[i++] = b; b->bidx = i - 1; } }
    /* rule 1: every block operand of the instructions, in order and each once;
     * then the next block, unless the last instruction is jump, m_br or m_ret
     * (an empty block falls through), or it is already listed */
    int nedges = 0;
    /* the rows were one dense nb x (nb+1) grid (1.2 GB at 4096 blocks):
     * each row's true capacity counted first, then one flat array; the fill
     * dedups within each row, so nsucc stays within capacity. */
    int *soff = xcalloc((size_t)(nb + 1), sizeof(int));
    long tot = 0;
    for (int i = 0; i < nb; i++) {
        soff[i] = (int)tot;
        MInst *last = NULL;
        for (MInst *in = blk[i]->first; in; in = in->next) {
            last = in;
            for (int k = 0; k < in->n_op; k++)
                if (in->o[k].kind == MO_BLOCK)
                    tot++;
        }
        if (i + 1 < nb && (!last || !ends_branch(last->op)))
            tot++;
    }
    soff[nb] = (int)tot;
    int *sflat = xcalloc((size_t)(tot ? tot : 1), sizeof(int));
    int **succ = xcalloc((size_t)nb, sizeof(int *));
    int *nsucc = xcalloc((size_t)nb, sizeof(int));
    for (int i = 0; i < nb; i++) {
        succ[i] = sflat + soff[i];
        for (MInst *in = blk[i]->first; in; in = in->next)
            for (int k = 0; k < in->n_op; k++)
                if (in->o[k].kind == MO_BLOCK) {
                    int s = block_index(in->o[k].blk);
                    int dup = 0;
                    for (int j = 0; s >= 0 && j < nsucc[i]; j++)
                        if (succ[i][j] == s)
                            dup = 1;
                    if (s >= 0 && !dup)
                        succ[i][nsucc[i]++] = s;
                }
        nedges += nsucc[i];
        MInst *last = NULL;
        for (MInst *in = blk[i]->first; in; in = in->next)
            last = in;
        int fall = i + 1 < nb && (!last || !ends_branch(last->op));
        int dup = 0;
        for (int j = 0; fall && j < nsucc[i]; j++)
            if (succ[i][j] == i + 1)
                dup = 1;
        if (fall && !dup)
            succ[i][nsucc[i]++] = i + 1;
    }
    /* the predecessors, in the order of their blocks: a counting pass over
     * the flat edges, then one fill -- the same order the per-block rows gave */
    int *poff = xcalloc((size_t)(nb + 1), sizeof(int));
    int *npred = xcalloc((size_t)nb, sizeof(int));
    for (int i = 0; i < nb; i++)
        for (int j = 0; j < nsucc[i]; j++)
            poff[succ[i][j] + 1]++;
    for (int i = 0; i < nb; i++)
        poff[i + 1] += poff[i];
    /* nedges counts the edges before the fallthrough was appended (the old
     * rows had slack); poff[nb] is the true total */
    int *pflat = xcalloc((size_t)(poff[nb] ? poff[nb] : 1), sizeof(int));
    int *pos = xcalloc((size_t)nb, sizeof(int));
    memcpy(pos, poff, (size_t)nb * sizeof(int));
    for (int i = 0; i < nb; i++)
        for (int j = 0; j < nsucc[i]; j++)
            pflat[pos[succ[i][j]]++] = i;
    for (int i = 0; i < nb; i++)
        npred[i] = poff[i + 1] - poff[i];
    /* rule 2: a depth-first search from the entry with an explicit stack;
     * an edge B->H with H on the stack when the edge is examined is a back
     * edge */
    char *state = xcalloc((size_t)nb, 1); /* 0 unvisited, 1 on the stack, 2 done */
    int *stk_b = xcalloc((size_t)nb + 1, sizeof(int));
    int *stk_k = xcalloc((size_t)nb + 1, sizeof(int));
    int *back_b = xcalloc((size_t)(nedges + 1), sizeof(int));
    int *back_h = xcalloc((size_t)(nedges + 1), sizeof(int));
    int nback = 0, sp = 0;
    state[0] = 1;
    while (sp >= 0) {
        int b = stk_b[sp], k = stk_k[sp];
        if (k < nsucc[b]) {
            stk_k[sp] = k + 1;
            int s = succ[b][k];
            if (state[s] == 0) {
                state[s] = 1;
                stk_b[++sp] = s;
                stk_k[sp] = 0;
            } else if (state[s] == 1) {
                back_b[nback] = b;
                back_h[nback++] = s;
            }
        } else {
            state[b] = 2;
            sp--;
        }
    }
    /* the loop of the header H: H plus every block that reaches a tail B of
     * one of H's back edges without passing through H; all back edges to the
     * same H make one loop. The depth of a block: the number of headers whose
     * loop contains it. */
    int *depth = xcalloc((size_t)nb, sizeof(int));
    char *reached = xcalloc((size_t)nb, 1);
    char *body = xcalloc((size_t)nb, 1);
    char *hdone = xcalloc((size_t)nb, 1);
    int *work = xcalloc((size_t)nb + 1, sizeof(int));
    for (int i = 0; i < nb; i++)
        if (state[i])
            reached[i] = 1;
    for (int e = 0; e < nback; e++) {
        int h = back_h[e];
        if (hdone[h])
            continue; /* the header's loops are computed together */
        hdone[h] = 1;
        memset(body, 0, (size_t)nb);
        body[h] = 1;
        for (int e2 = e; e2 < nback; e2++)
            if (back_h[e2] == h) {
                int b = back_b[e2], wsp = 0;
                if (!body[b]) {
                    body[b] = 1;
                    work[wsp++] = b;
                }
                while (wsp > 0) {
                    int x = work[--wsp];
                    for (int j = 0; x != h && j < npred[x]; j++) {
                        int q = pflat[poff[x] + j];
                        if (reached[q] && !body[q]) {
                            body[q] = 1;
                            work[wsp++] = q;
                        }
                    }
                }
            }
        for (int x = 0; x < nb; x++)
            if (body[x])
                depth[x]++;
    }
    /* rule 5: one term per read and per write occurrence */
    for (int i = 0; i < nb; i++) {
        int term = 1 << (3 * (depth[i] < 3 ? depth[i] : 3));
        for (MInst *in = blk[i]->first; in; in = in->next)
            for (int k = 0; k < in->n_op; k++) {
                int role = 0;
                if (in->o[k].kind == MO_VREG)
                    role = vreg_role(in->op, k);
                else if (in->o[k].kind == MO_FRAME)
                    role = home_role(in->op, k);
                if (role)
                    weight[in->o[k].v] += term;
            }
    }
    free(state); free(reached); free(body); free(hdone); free(work);
    free(stk_b); free(stk_k); free(back_b); free(back_h); free(depth);
    free(succ); free(nsucc); free(soff); free(sflat);
    free(poff); free(pos); free(pflat); free(npred); free(blk);
    return weight;
}

/* rule 5: colour the graph; what select cannot colour spills (rule 7 chose
 * it by cost); the fixed vregs never colour. Returns the spill count. */
static int ra_colorize(MFunc *f, int k)
{
    int *weight = ra_weights(f);
    int *removed = ra_new((size_t)(ra_nv ? ra_nv : 1) * sizeof(int));
    int *stack = ra_new((size_t)(ra_nv ? ra_nv : 1) * sizeof(int));
    ra_col = ra_new((size_t)(ra_nv ? ra_nv : 1) * sizeof(int));
    for (int v = 0; v < ra_nv; v++)
        removed[v] = ra_fixed[v]; /* rule 1: these keep their home */
    int n = ra_simplify(removed, stack, weight, k);
    int nsp = 0;
    for (int t = n - 1; t >= 0; t--) {
        int v = stack[t];
        int avail = k == 11 ? 0xFFE : 0xFFC; /* two-pass - the k=11
         * pass colours r1-r11; the retry colours r2-r10, leaving r1 and r11
         * for the rewrite's scratch (ra_free_reg scans r1-r11, so r1 is
         * found free first) */
        for (int p = ra_ado[v]; p < ra_ado[v + 1]; p++) {
            int u = ra_adjv(p);
            if (u >= ra_nv)
                avail &= ~(1 << (u - ra_nv));
            else if (ra_col[u] >= 1)
                avail &= ~(1 << ra_col[u]);
        }
        ra_col[v] = ra_pick(v, avail, k);
        if (!ra_col[v])
            nsp++;
    }
    free(weight);
    return nsp;
}

/* the smallest r1-r11 not in used */
static int ra_free_reg(int used)
{
    for (int r = 1; r <= 11; r++)
        if (!((used >> r) & 1))
            return r;
    ra_rwfail = 1; /* the rewrite reports this and the caller
                    * retries with k=10 instead of the allocator dying */
    return 0;
}

/* the operand a vreg becomes: its register, or its home loaded into a free
 * scratch (a spilled vreg); the load goes before the instruction in c */
static MOperand ra_vreg_op(MList *c, int v, int *used)
{
    if (ra_col[v] >= 1)
        return mop_preg(ra_col[v]);
    int r = ra_free_reg(*used);
    *used |= 1 << r;
    ra_load(c, v, r);
    return mop_preg(r);
}

/* an M_COPY: a side that is a vreg or a vreg's home becomes its register, a
 * spilled side its home (loaded when the other side is a register). Rule 8
 * deletes a copy whose sides land on one register, but the copies stay: the
 * check's record of the instruction is the only thing that carries the value
 * into the destination register, and m_copy rN, rN is a harmless no-op */
static void ra_copy(MList *l, MInst *i, int nv, int *used)
{
    MOperand od = i->o[0], os = i->o[1];
    int dv = od.kind == MO_VREG || (od.kind == MO_FRAME && od.v < nv) ? od.v : -1;
    int sv = os.kind == MO_VREG || (os.kind == MO_FRAME && os.v < nv) ? os.v : -1;
    if (dv < 0 && sv < 0)
        return;
    int rd = dv >= 0 ? ra_col[dv] : 0, rs = sv >= 0 ? ra_col[sv] : 0;
    if (dv >= 0 && sv >= 0 && rd == 0 && rs == 0) {
        /* home-to-home: frame.c would route it through a fixed r3 that may
         * hold a live colour; use a scratch that holds nothing live */
        int r = 0;
        for (int x = 1; x <= 11; x++)
            if (!(*used & (1 << x))) {
                r = x;
                break;
            }
        if (r) {
            MInst *m = mlist_inst3(l, M_READ, mop_frame(sv, 0), mop_preg(14), mop_preg(r));
            m->rec = rec_new(RC_LOAD);
            m = mlist_inst3(l, M_WRITE, mop_frame(dv, 0), mop_preg(14), mop_preg(r));
            m->rec = rec_new(RC_STORE);
            m->rec->val = -1;
            return;
        }
    }
    if (rd >= 1 && rd == rs) {
        if (!i->rec)
            return; /* both sides on one register: the copy is a pure no-op */
        /* under --ra-check the drop must not lose the record: the
         * rec is the only thing that puts the destination vreg into the
         * destination register's set (racheck's copy-loader branch), so a
         * kept self-copy carries it (the self-copy's transfer is then a
         * no-op: the destination joins the register it is already in) */
        MInst *n = xmalloc(sizeof *n);
        *n = *i;
        n->o[0] = mop_preg(rd);
        n->o[1] = mop_preg(rs);
        REC *r = rec_new(RC_INPUT);
        r->pos[0] = 0;
        r->v[0] = dv;
        r->w[0] = 1;
        r->n = 1;
        n->rec = r;
        mlist_append(l, n);
        return;
    }
    MInst *n = xmalloc(sizeof *n);
    *n = *i;
    if (dv >= 0)
        n->o[0] = rd >= 1 ? mop_preg(rd) : mop_frame(dv, 0);
    if (sv >= 0)
        n->o[1] = rs == 0 && rd == 0 ? mop_frame(sv, 0) : ra_vreg_op(l, sv, used);
    mlist_append(l, n);
}

/* rule 6's rewrite over one block: every vreg becomes a register or a
 * load/store through its home; the M_COPYs go through ra_copy. A spill's
 * scratch register must hold no live coloured vreg's value, so the picks
 * avoid the registers of the vregs live after the instruction (the
 * instruction-level liveness, from the block's live-out backwards). */
/* one backward liveness step: cur becomes live-before of instruction i */
static void cur_step(MInst *i, int nv, int drop, unsigned *cur, int *buf)
{
    int nrd, ntot;
    inst_nodes(i, nv, drop, buf, &nrd, &ntot);
    for (int j = nrd; j < ntot; j++) {
        int c = ra_cidx[~buf[j]];
        if (c >= 0)
            cur[c >> 5] &= ~(1u << (c & 31));
    }
    for (int j = 0; j < nrd; j++) {
        int c = ra_cidx[buf[j]];
        if (c >= 0)
            cur[c >> 5] |= 1u << (c & 31);
    }
}

static int ra_rewrite(MBlock *b, int bi, int nv, MList *out)
{
    MList l;
    mlist_init(&l);
    MInst **rev = ra_rev; /* hoisted out of the per-block loop */
    int t = 0;
    for (MInst *i = b->first; i; i = i->next)
        rev[t++] = i;
    int ninst = t; /* one walk, not two */
    MList *units = ra_units;
    unsigned *cur = ra_rcur;
    memcpy(cur, ra_lout + (size_t)bi * ra_nw, (size_t)ra_nw * sizeof(unsigned));
    int buf[40];
    for (t = ninst - 1; t >= 0; t--) {
        MInst *i = rev[t];
        MList *one = &units[t]; /* the instruction's load, itself and store */
        mlist_init(one);
        int drop = 0; /* as in ra_build, may this ret drop r1/r2's reads */
        if (i->op == M_RET)
            drop = ra_loop && ret_rd_ok(rev, t, 0);
        int nopr = mops[i->op].n_op;
        int used = mops[i->op].imp_reads & 0xFFE;
        for (int w = 0; w < ra_nw; w++) /* the live vregs' registers */
            for (unsigned x = cur[w]; x; x &= x - 1) {
                int L = ra_cand[w * 32 + ctz32(x)];
                if (L < nv && ra_col[L] >= 1)
                    used |= 1 << ra_col[L];
            }
        for (int k = 0; k < nopr; k++) {
            MOperand o = i->o[k];
            if (o.kind == MO_PREG && o.v >= 1 && o.v <= 11)
                used |= 1 << o.v;
            else if (o.kind == MO_VREG && ra_col[o.v] >= 1)
                used |= 1 << ra_col[o.v];
        }
        /* a vreg this instruction writes and does not read has its old value
         * dead here, so its register may hold this instruction's scratch load
         * (the load lands before the instruction, which then overwrites it) */
        for (int k = 0; k < nopr; k++) {
            MOperand o = i->o[k];
            if (o.kind != MO_VREG || mops[i->op].role[k] != MR_WRITE || ra_col[o.v] < 1)
                continue;
            int rd = 0;
            for (int j = 0; j < nopr; j++)
                if (j != k && i->o[j].kind == MO_VREG && i->o[j].v == o.v)
                    rd = 1;
            if (!rd) { /* keep the bit if another operand shares the colour: its
                          value is read by this instruction before the write */
                int c = ra_col[o.v], share = 0;
                for (int j = 0; j < nopr; j++)
                    if (j != k && ((i->o[j].kind == MO_VREG && ra_col[i->o[j].v] == c) ||
                                   (i->o[j].kind == MO_PREG && i->o[j].v == c)))
                        share = 1;
                if (!share)
                    used &= ~(1 << c);
            }
        }
        used |= mops[i->op].imp_reads & 0xFFE; /* implicit reads stay occupied */
        if (i->op == M_COPY) {
            ra_copy(one, i, nv, &used);
            cur_step(i, nv, drop, cur, buf);
            continue;
        }
        if (i->op == M_ARG) {
            /* frame.c lowers M_ARG through a fixed scratch (r1) that may hold a
             * live vreg's colour; lower it here through a scratch that holds
             * nothing live, with records for --ra-check */
            int r = 0;
            for (int x = 1; x <= 11; x++)
                if (!(used & (1 << x))) {
                    r = x;
                    break;
                }
            int off = ra_var ? 4 * i->o[1].v : 4 * (i->o[1].v - 4);
            if (r && off >= -32768 && off <= 32767) {
                MInst *m = mlist_inst3(one, M_READ, mop_imm(off), mop_preg(14), mop_preg(r));
                m->rec = rec_new(RC_LOAD);
                m = mlist_inst3(one, M_WRITE, i->o[0], mop_preg(14), mop_preg(r));
                m->rec = rec_new(RC_STORE);
                m->rec->val = -1;
            }
            cur_step(i, nv, drop, cur, buf);
            continue;
        }
        if (i->op == M_ARGADDR) {
            /* same bug as M_ARG: frame.c lowers through a fixed r3; use a free
             * scratch and records so --ra-check can see the move */
            int r = 0;
            for (int x = 1; x <= 11; x++)
                if (!(used & (1 << x))) {
                    r = x;
                    break;
                }
            int off = 4 * i->o[1].v;
            if (r && off >= -32768 && off <= 32767) {
                MInst *a = mlist_inst3(one, M_ADD, mop_preg(14), mop_imm(off), mop_preg(r));
                a->rec = rec_new(RC_INPUT); /* no entries: the checker just clears r */
                MInst *m = mlist_inst3(one, M_WRITE, i->o[0], mop_preg(14), mop_preg(r));
                m->rec = rec_new(RC_STORE);
                m->rec->val = -1;
            }
            cur_step(i, nv, drop, cur, buf);
            continue;
        }
        MInst *n = xmalloc(sizeof *n);
        *n = *i;
        int wreg = 0, wv = -1, tmp = 0;
        for (int pass = 0; pass < 2; pass++) /* reads first, then the write:
         * the substitution order does not change machine semantics, and a
         * spilled write may reuse a load scratch of this instruction's own
         * reads whatever slot it is in (the instruction reads before it
         * writes) -- m_eq & co write their FIRST operand */
        for (int k = 0; k < nopr; k++) {
            MRole ro = mops[i->op].role[k];
            if ((pass == 0) == (ro == MR_WRITE))
                continue;
            MOperand o = i->o[k];
            if (o.kind != MO_VREG)
                continue;
            if (ro == MR_WRITE) {
                if (ra_col[o.v] >= 1)
                    n->o[k] = mop_preg(ra_col[o.v]);
                else {
                    int w = 0;
                    for (int r = 1; r <= 11; r++)
                        if (!((used >> r) & 1)) {
                            w = r;
                            break;
                        }
                    if (!w)
                        for (int r = 1; r <= 11; r++)
                            if ((tmp >> r) & 1) {
                                w = r;
                                break;
                            }
                    if (!w)
                        w = ra_free_reg(used | (mops[i->op].imp_writes & 0xFFE));
                    used |= 1 << w;
                    n->o[k] = mop_preg(w);
                    wv = o.v;
                    wreg = w;
                }
            } else {
                int u0 = used;
                n->o[k] = ra_vreg_op(one, o.v, &used);
                tmp |= used & ~u0; /* this instruction's load scratch */
            }
        }
        mlist_append(one, n);
        if (wreg)
            ra_store(one, wv, wv, wreg);
        cur_step(i, nv, drop, cur, buf); /* cur for the instruction before */
    }
    if (ra_rwfail) /* no scratch for a spill load or store; the block
                    * is left as it was and the caller retries with k=10 */
        return 0;
    for (t = 0; t < ninst; t++) /* the units in program order */
        for (MInst *i = units[t].first; i;) {
            MInst *in = i->next;
            i->next = NULL;
            mlist_append(&l, i);
            i = in;
        }
    *out = l;
    return 1;
}

/* --ralloc=graph: the allocator's entry: colour, spill, rewrite */
void ra_graph(MFunc *f)
{
    ra_var = f->is_variadic;
    /* number the blocks before the no-vreg return: racheck's mir_ra_run
     * reads bidx after ra_graph, and a function with no vregs returns here,
     * before ra_build numbered them (ra_build renumbers the same way) */
    { int i = 0; for (MBlock *b = f->first; b; b = b->next) b->bidx = i++; }
    if (f->nvregs == 0)
        return;
    ra_build(f);
    ra_scan(f);
    int maxni = 1; /* size the hoisted rewrite arrays; a 600-block
                    * function exhausted the arena with per-block ones */
    int nblocks = 0;
    for (MBlock *b = f->first; b; b = b->next) {
        int ni = 0;
        for (MInst *i = b->first; i; i = i->next)
            ni++;
        nblocks++;
        if (ni > maxni)
            maxni = ni;
    }
    ra_rev = ra_new((size_t)maxni * sizeof(MInst *));
    ra_units = ra_new((size_t)maxni * sizeof(MList));
    ra_rcur = ra_new((size_t)ra_nw * sizeof(unsigned));
    MList *news = ra_new((size_t)(nblocks ? nblocks : 1) * sizeof(MList));
    /* colour and rewrite, committing the blocks only once every
     * block's rewrite succeeded. A spill's load or store needs a scratch
     * register, and with all of r1-r11 coloured there may be none (gen seed
     * 7450: 23 functions). The rewrite reports that instead of the
     * allocator dying; the k=10 retry then colours r2-r10, leaving r1 and
     * r11 free for the scratch, and rewrites every block. Functions that
     * colour and rewrite at k=11 - all of them in the benchmarks - keep
     * today's code exactly. */
    int ok = 0;
    int nb = 0;
    for (int k = 11; k >= 10 && !ok; k--) {
        ra_colorize(f, k);
        ra_coalesce();
        ra_rwfail = 0;
        ok = 1;
        nb = 0;
        for (MBlock *b = f->first; b; b = b->next) {
            if (!ra_rewrite(b, nb, f->nvregs, &news[nb])) {
                ok = 0;
                break;
            }
            nb++;
        }
    }
    if (!ok)
        fatal("ra: no scratch register for a spill");
    nb = 0;
    for (MBlock *b = f->first; b; b = b->next)
        mlist_swap(b, &news[nb++]);

    if (mir_ra_dump) {
        fprintf(stderr, "%s:\n", f->name);
        for (int v = 0; v < ra_nv; v++)
            fprintf(stderr, "  v%d: %s\n", v,
                    ra_col[v] >= 1 ? format("r%d", ra_col[v]) : "spill");
    }
    ra_freeall();
}