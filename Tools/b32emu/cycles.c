/* The cycle model of B32P4, the pipeline part.
   The pipeline is one instruction per cycle at best; the first
   instruction is fetched during the reset and retires in cycle 4. Everything that
   comes on top of that, from the RTL:

   - a redirect (a taken branch, a jump, a jumpr, a halt, a reti, an interrupt, a
     ccache) flushes the three instructions behind it: the next step retires 3 later.
   - a divide stays in the EX for its steps of the divider: 33 extra cycles, 49 for a
     divfp (cpu_divider, busy = start || steps != 0, 32 or 48 steps).
   - a read or write in the EX waits 1 cycle for a write in the MEM (the one address
     port of the L1D), and a pop waits for a push in the MEM (the stack's block RAM).
   - a late result (a read, a pop, a multiply, a divide, a readintid) that the next
     step reads makes it wait 1 cycle in the ID.
   - a bus access (a data read of the ROM region or the I/O region, a write of the I/O
     region) waits for the answer, 3 extra cycles with the testbench's bus model (it
     answers in the cycle after the request, D = 1, and the request and the answer
     each take a cycle of their own).
   - a read of a CPU-internal I/O register, or of an unmapped address, waits 1 cycle
     for the slow word.
   - a ccache walks the two empty caches, two cycles per line, and its redirect
     flushes the instructions behind it. While the reset walk (the same number of
     lines) is still running, its request is dropped and it retires when that walk
     ends.

   A step is described by its instruction word and its Retired: the registers it read
   (the fields, as cpu_decoder's reads_areg and reads_breg), the register it wrote,
   the regions of its read and write (the REGION_* of cpu.h), and its redirect. */
#include "cycles.h"

#include "cpu.h"

#include <stdio.h>
#include <stdlib.h>

/* The cycle the cache controller is idle after the reset's walk, at the default lines. */
#define RESET_WALK_END 129
/* The SDRAM line model's latency: the first word, L cycles after it saw the request. */
#define SDRAM_L 7
/* From the end of l1d_writing to a current output of the L1D, read again. */
#define REREAD 1
/* The same for the L1I. */
#define IREREAD 1
/* Code below this address is in SDRAM, fetched through the L1I. */
#define SDRAM_END 0x04000000u
/* A request of IF the controller sees this many cycles before a redirect still fills. */
#define DROP_SLACK 0
/* The walk's cycle that finds line 0 dirty, from the cycle the clear was seen. */
#define WALK_DIRTY_AT 1

/* The classes, as the one-hot outputs of cpu_decoder. */
enum {
    CLS_NONE, CLS_ALU, CLS_MULT, CLS_DIV, CLS_DIVFP, CLS_READ, CLS_WRITE, CLS_PUSH,
    CLS_POP, CLS_BRANCH, CLS_JUMP, CLS_JUMPR, CLS_INTID, CLS_RETI, CLS_CCACHE, CLS_HALT
};

static int classify(uint32_t word)
{
    uint32_t op = word >> 28, o = (word >> 24) & 0xF;

    switch (op) {
    case 0:
    case 1: /* ARITH, ARITHC: 1000, 1001 and 1111 are reserved */
        return (o > 7 && o < 10) || o == 15 ? CLS_NONE : CLS_ALU;
    case 2:
    case 3: /* ARITHM, ARITHMC */
        if (o <= 2 || o >= 14)
            return CLS_MULT;
        if (o >= 3 && o <= 7)
            return o == 5 ? CLS_DIVFP : CLS_DIV;
        return CLS_NONE;
    case 4:  return CLS_RETI;
    case 5:  return CLS_ALU; /* SAVPC: the single-cycle ALU with the pc */
    case 6:  return ((word >> 1) & 3) == 3 ? CLS_NONE : CLS_BRANCH; /* branch_ok */
    case 7:  return CLS_CCACHE;
    case 8:  return CLS_JUMPR;
    case 9:  return CLS_JUMP;
    case 10: return CLS_POP;
    case 11: return CLS_PUSH;
    case 12: return CLS_INTID;
    case 13: return (word & 0xF) <= 2 ? CLS_WRITE : CLS_NONE; /* write_ok */
    case 14: { /* read_ok, the size is [7:4] */
        uint32_t s = (word >> 4) & 0xF;
        return (s == 0 || s == 1 || s == 2 || s == 5 || s == 6) ? CLS_READ : CLS_NONE;
    }
    case 15: return CLS_HALT;
    }
    return CLS_NONE;
}

/* The result only exists at the end of MEM: reads, pops, multiplies, divides and
   readintid (cpu_decoder's late). */
static int late(int cls)
{
    return cls == CLS_MULT || cls == CLS_DIV || cls == CLS_DIVFP || cls == CLS_READ ||
           cls == CLS_POP || cls == CLS_INTID;
}

/* The source registers the step reads, as cpu_decoder's reads_areg and reads_breg:
   the fields, whatever the operation uses. */
static uint16_t sregs(uint32_t word, int cls)
{
    uint16_t s = 0;

    switch (cls) {
    case CLS_ALU: /* ARITHC: A is [7:4]; ARITH: A [11:8] and B [7:4]; SAVPC: none */
        if ((word >> 28) == 0)
            s |= (1u << ((word >> 8) & 0xF)) | (1u << ((word >> 4) & 0xF));
        else if ((word >> 28) == 1)
            s |= 1u << ((word >> 4) & 0xF);
        break;
    case CLS_MULT:
    case CLS_DIV:
    case CLS_DIVFP: /* ARITHMC: A is [7:4]; ARITHM: A [11:8] and B [7:4] */
        if ((word >> 28) == 2)
            s |= (1u << ((word >> 8) & 0xF)) | (1u << ((word >> 4) & 0xF));
        else
            s |= 1u << ((word >> 4) & 0xF);
        break;
    case CLS_READ:
    case CLS_WRITE:
    case CLS_BRANCH:
        s |= 1u << ((word >> 8) & 0xF);
        if (cls != CLS_READ)
            s |= 1u << ((word >> 4) & 0xF);
        break;
    case CLS_JUMPR:
    case CLS_PUSH:
        s |= 1u << ((word >> 4) & 0xF);
        break;
    }
    return s;
}

void cycles_init(Cycles *c)
{
    c->retire = 0;
    c->word = 0;
    c->cls = CLS_NONE;
    c->dreg = 0;
    c->mextra = 0;
    c->redirect = NO_REDIRECT;
    c->l1i_lines = c->l1d_lines = CYCLES_LINES;
    c->perfect_caches = 0;
    for (int i = 0; i < CYCLES_MAX_LINES; i++) {
        c->l1d_line[i] = 0;
        c->l1d_valid[i] = 0;
        c->l1d_dirty[i] = 0;
    }
    c->ctrl_free = RESET_WALK_END;
    c->l1d_free = RESET_WALK_END;
    c->sdram_free = 0;
    c->l1d_wstart = c->l1i_wstart = 0;
    c->fill_line = 0xFFFFFFFFu;
    c->fill_first = 0;
    c->fill_word0 = 0;
    for (int i = 0; i < CYCLES_MAX_LINES; i++) {
        c->l1i_line[i] = 0;
        c->l1i_valid[i] = 0;
    }
    c->l1i_free = RESET_WALK_END;
    c->ifill_line = 0xFFFFFFFFu;
    c->ifill_first = 0;
    c->ifill_word0 = 0;
    c->qn = 0;
    c->pend = 0;
    c->pend_pc = c->pend_t = 0;
    c->last_f = 0;
    c->e_prev = 0;
    c->m_prev = 0;
    c->f_prev = 0;
    c->d_step = 0;
    c->hn = 0;
    c->base = 0;
    c->next_check = 0;   /* the first instruction: in IF in cycle 0 */
    c->redirected = 1;
}

/* The cache sizes as the options ask them (main.c checked the range: a power of two,
   8 to CYCLES_MAX_LINES); the reset's walk ends one past the larger cache's last line. */
void cycles_set_lines(Cycles *c, int l1i, int l1d)
{
    c->l1i_lines = l1i;
    c->l1d_lines = l1d;
    c->ctrl_free = c->l1d_free = c->l1i_free = c->base + (uint32_t)(l1i > l1d ? l1i : l1d) + 1;
}

static uint32_t max_u(uint32_t a, uint32_t b) { return a > b ? a : b; }
static void l1i_before(Cycles *c, uint32_t t);
static void queue_fixup(Cycles *c, uint32_t e, uint32_t m);

/* Whether the pipeline holds still in cycle a (stall_if): one of the last steps stays
   in ID, EX or MEM from cycle a to a + 1. */
static int stalled_at(const Cycles *c, uint32_t a)
{
    for (int i = 0; i < c->hn; i++) {
        if (c->hd[i] <= a && c->he[i] > a + 1)
            return 1;
        if (c->he[i] <= a && c->hm[i] > a + 1)
            return 1;
        if (c->hm[i] <= a && c->hr[i] > a + 1)
            return 1;
    }
    return 0;
}

/* A ccache or ccached (caches.md: "Clears"), whose request MEM would make in the cycle
   before `cycle`. The controller takes it when it's idle (after the reset's walk, a
   fill); the walk takes two cycles per line, and a dirty line of the L1D is written
   back on the way: the SDRAM model sees the write when it's idle, asks for the words
   in the 8 cycles after, and the walk goes on in the cycle after the last one. Every
   entry is invalid afterwards (the L1I isn't modelled yet). Returns the retire cycle. */
static uint32_t clear_caches(Cycles *c, uint32_t cycle, int data_only)
{
    uint32_t start, extra = 0;
    /* A CCACHED walk ends at L1D_LINES - 1 (the RTL's walk_last), a full one at the
       larger cache's last line. */
    int dl = c->l1d_lines, il = c->l1i_lines, n = data_only ? dl : (dl > il ? dl : il);

    l1i_before(c, cycle - 1);
    start = max_u(cycle, c->ctrl_free);

    for (int i = 0; i < n; i++) {
        if (i < dl && c->l1d_valid[i] && c->l1d_dirty[i]) {
            uint32_t at = start + 2 * (uint32_t)i + WALK_DIRTY_AT + extra; /* WRITE_BACK */
            uint32_t x = max_u(at + 1, c->sdram_free);                 /* seen */
            c->sdram_free = x + SDRAM_L + 6;
            extra += x + 9 - at;
        }
        if (i < dl)
            c->l1d_valid[i] = c->l1d_dirty[i] = 0;
        if (!data_only && i < il)
            c->l1i_valid[i] = 0;
    }
    c->l1d_wstart = start;
    if (!data_only)
        c->l1i_wstart = start;
    cycle = start + 2 * (uint32_t)n + 2 + extra;
    c->ctrl_free = c->l1d_free = cycle - 1;
    if (!data_only)
        c->l1i_free = cycle - 1;
    c->fill_line = 0xFFFFFFFFu;
    c->ifill_line = 0xFFFFFFFFu;
    return cycle;
}

/* IF checks the L1I for the instruction at pc in cycle t (caches.md: "Hits", "The
   current rule", "Early restart"; the L1I is read in the cycle before, at the fetch
   address). Returns 1 and the cycle IF has the instruction in *f, or 0 for a miss,
   with the cycle the request is set in *f. Code in the ROM always hits. */
static int l1i_lookup(Cycles *c, uint32_t t, uint32_t pc, uint32_t *f, int *arr)
{
    uint32_t line = (pc >> 5) & 0x1FFFFF, w = (pc >> 2) & 7;
    int i = (int)(line & (uint32_t)(c->l1i_lines - 1));

    *arr = 0;
    if (c->perfect_caches || pc >= SDRAM_END) { /* a perfect cache: every fetch hits */
        *f = t;
        return 1;
    }
    /* Read while the controller wrote, or from the line it's filling (its tag is only
       written with the last word): the word comes from the fill, or after it. */
    if (t <= c->l1i_free && (t > c->l1i_wstart || line == c->ifill_line)) {
        uint32_t arrives = c->ifill_word0 + ((w - c->ifill_first) & 7);
        if (line == c->ifill_line && arrives >= t) {
            *f = arrives;                        /* straight-line code follows the fill */
            *arr = 1;
            return 1;
        }
        t = c->l1i_free + IREREAD;               /* wait until the writing ends, again */
    }
    if (!(c->l1i_valid[i] && c->l1i_line[i] == line) && t == c->l1i_wstart &&
        t <= c->l1i_free) {
        /* A miss seen as the controller's take of another L1I request arrives: the take
           clears the request, and from the next cycle the output isn't current. */
        t = c->l1i_free + IREREAD;
    }
    *f = t;
    return c->l1i_valid[i] && c->l1i_line[i] == line;
}

/* The controller takes IF's pending request (when it's idle) and fills the line;
   returns the cycle IF has the instruction (early restart: its word comes first). */
static uint32_t l1i_commit(Cycles *c)
{
    uint32_t line = (c->pend_pc >> 5) & 0x1FFFFF;
    int i = (int)(line & (uint32_t)(c->l1i_lines - 1));
    uint32_t s = max_u(c->pend_t + 1, c->ctrl_free);
    uint32_t q = max_u(s + 1, c->sdram_free);

    c->pend = 0;
    c->l1i_wstart = s + 1;                       /* taken at the end of s */
    c->ifill_line = line;
    c->ifill_first = (c->pend_pc >> 2) & 7;
    c->ifill_word0 = q + SDRAM_L;
    c->sdram_free = q + SDRAM_L + 8;
    c->l1i_free = q + SDRAM_L + 9;
    c->ctrl_free = c->l1i_free;
    c->l1i_line[i] = line;
    c->l1i_valid[i] = 1;
    return c->ifill_word0;
}

/* Before MEM's request (a miss, a clear) set in cycle t: an L1I request that the
   controller sees in an earlier cycle goes first; in the same cycle, MEM's wins. */
/* Re-time IF's pending request: the ones queued before it move to ID one by one, never
   while the pipeline holds still (the steps so far, the current one in EX from e_prev to
   m_prev, and in MEM from m_prev until mem_end). Counted up to `limit` at most. */
static void pend_retime(Cycles *c, uint32_t limit, uint32_t mem_end)
{
    uint32_t x = c->d_step;

    if (!c->pend)
        return;
    queue_fixup(c, c->e_prev, c->m_prev);
    for (int i = 0; i <= c->qn && x <= limit; i++) {
        uint32_t lo = i < c->qn ? max_u(c->qf[i] + 1, i == 0 ? c->e_prev : x + 1) : x;
        x = max_u(x, lo);
        while (x <= limit && (stalled_at(c, x - 1) ||
                              (c->e_prev <= x - 1 && c->m_prev > x) ||
                              (x - 1 >= c->m_prev && x - 1 < mem_end)))
            x++;
    }
    if (c->pend_t < x)
        c->pend_t = x;
}

static void l1i_before(Cycles *c, uint32_t t)
{
    pend_retime(c, t + 1, 0xFFFFFFFFu);      /* MEM waits for this request */
    if (c->pend && max_u(c->pend_t + 1, c->ctrl_free) < t + 1) {
        uint32_t f = l1i_commit(c);
        c->qpc[c->qn] = c->pend_pc;
        c->qarr[c->qn] = 1;
        c->qfree[c->qn] = c->l1i_free;
        c->qf[c->qn++] = f;
        c->last_f = f;
    }
}

/* The third instruction behind a step: IF checks it as the step enters MEM, when the
   one behind doesn't wait for the step's late result. Its request goes before MEM's
   when the controller sees it first (MEM's may wait for a reread). */
/* The fetches queued ahead whose word came from the SDRAM port while the pipeline held
   still (the steps so far, or the current one waiting in EX from e to m) lost it: IF
   reads them again after the fill, and each one after another a cycle later. */
static void queue_fixup(Cycles *c, uint32_t e, uint32_t m)
{
    for (int i = 0; i < c->qn; i++) {
        uint32_t f = c->qf[i];
        if (c->qarr[i] && (stalled_at(c, f) || (e <= f && m > f + 1) ||
                           (c->d_step <= f && e > f + 1))) { /* held in ID, EX */
            f = max_u(c->qfree[i] + IREREAD, f + 1);
            c->qarr[i] = 0;
        }
        if (i > 0 && f < c->qf[i - 1] + 1)
            f = c->qf[i - 1] + 1;
        c->qf[i] = f;
    }
    if (c->qn)
        c->last_f = c->qf[c->qn - 1];
}

static void third_ahead(Cycles *c)
{
    /* The one behind enters ID after IF had it and the step left ID, and EX as the
       step enters MEM; the third is checked as the second moves to ID then. */
    uint32_t d1 = max_u(c->qf[0] + 1, c->e_prev), e1 = max_u(d1 + 1, c->m_prev);
    uint32_t next = c->qpc[1] + 4, f, t = max_u(c->last_f + 1, e1);
    int arr;

    if (l1i_lookup(c, t, next, &f, &arr)) {
        c->qpc[2] = next;
        c->qarr[2] = arr;
        c->qfree[2] = c->l1i_free;
        c->qf[2] = f;
        c->qn = 3;
        c->last_f = f;
    }
    else {
        c->pend = 1;
        c->pend_pc = next;
        c->pend_t = f;
    }
}

/* IF fetches ahead, up to two instructions behind the current step, sequentially;
   it stops at a miss until the controller takes it. The instruction k is checked in
   the cycle after k-1, and not before k-2 enters EX (IF holds one instruction). */
static void if_ahead(Cycles *c, uint32_t pc, uint32_t e_prev, uint32_t e_cur)
{
    while (!c->pend && c->qn < 2) {
        uint32_t next = c->qn ? c->qpc[c->qn - 1] + 4 : pc + 4, f;
        uint32_t t = max_u(c->last_f + 1, c->qn == 0 ? e_prev : e_cur);
        int arr;

        if (l1i_lookup(c, t, next, &f, &arr)) {
            c->qpc[c->qn] = next;
            c->qarr[c->qn] = arr;
            c->qfree[c->qn] = c->l1i_free;
            c->qf[c->qn++] = f;
            c->last_f = f;
        }
        else {
            c->pend = 1;
            c->pend_pc = next;
            c->pend_t = f;
        }
    }
}

/* An access of SDRAM through the L1D, by an instruction whose MEM would check the tag
   in cycle t (caches.md: "The current rule", "Misses", "Early restart"). Returns the
   cycle in which MEM is done with it: the instruction retires in the cycle after. */
static uint32_t l1d_access(Cycles *c, uint32_t t, uint32_t addr, int is_write)
{
    uint32_t line = (addr >> 5) & 0x1FFFFF, w = (addr >> 2) & 7;
    int i = (int)(line & (uint32_t)(c->l1d_lines - 1));
    uint32_t s, q;

    if (c->perfect_caches)
        return t;                               /* a perfect cache: every access hits */
    if (t <= c->l1d_free && t > c->l1d_wstart) {
        /* The L1D is read in the cycle before (in EX). A fill was still writing it
           then, so the output isn't current. A read of a word of
           the line being filled takes it as it arrives, if it hasn't passed. */
        uint32_t arrives = c->fill_word0 + ((w - c->fill_first) & 7);
        if (!is_write && line == c->fill_line && arrives >= t)
            return arrives;
        t = c->l1d_free + REREAD; /* wait until the writing ends, read again */
    }
    if (c->l1d_valid[i] && c->l1d_line[i] == line) {
        if (is_write)
            c->l1d_dirty[i] = 1;
        return t;
    }
    l1i_before(c, t);
    s = max_u(t + 1, c->ctrl_free);              /* the controller sees the request */
    q = max_u(s + 1, c->sdram_free);             /* the SDRAM model sees sdram_req */
    if (c->l1d_valid[i] && c->l1d_dirty[i])      /* write the old line back first */
        q = max_u(q + 9, q + SDRAM_L + 6);
    c->l1d_wstart = s + 1;
    c->fill_line = line;
    c->fill_first = w;
    c->fill_word0 = q + SDRAM_L;                 /* the needed word, first */
    c->sdram_free = q + SDRAM_L + 8;             /* the cycle after the last word */
    c->l1d_free = q + SDRAM_L + 9;
    c->ctrl_free = c->l1d_free;
    c->l1d_line[i] = line;
    c->l1d_valid[i] = 1;
    c->l1d_dirty[i] = 0;
    if (!is_write)
        return c->fill_word0;                    /* early restart */
    c->l1d_dirty[i] = 1;                         /* a write waits for the whole line */
    return c->l1d_free + REREAD;
}


/* Phase A of a step: IF, ID and EX. Returns its last cycle in EX (where the CPU decides
   to take an interrupt). It only needs the instruction word, its pc and the word after. */
uint32_t cycles_begin(Cycles *c, uint32_t word, uint32_t pc, uint32_t next_word)
{
    int cls = classify(word);
    int dep = 0;
    int own_dreg = late(cls) ? (int)(word & 0xF) : 0; /* a late result's register: D */
    uint32_t cycle;

    if (!c->retire) {
        cycle = c->base + 4; /* fetched during the reset, in IF in cycle 0, in WB in 4 */
    }
    else {
        cycle = c->retire + 1;
        if (c->redirect != NO_REDIRECT)
            cycle += 3; /* the three instructions it flushed, refetched at the target */
        if (late(c->cls) && c->dreg && (sregs(word, cls) & (1u << c->dreg))) {
            cycle += 1; /* the late result, in the WB when it moves on */
            dep = 1;
        }
        if ((cls == CLS_READ || cls == CLS_WRITE) && c->cls == CLS_WRITE)
            cycle += 1; /* the one address port of the L1D */
        if (cls == CLS_POP && c->cls == CLS_PUSH)
            cycle += 1; /* the stack's read and write at the same edge */
    }
    /* The cycle IF had this instruction: fetched ahead, or (after a redirect) now. */
    uint32_t f, d_cur = 0;
    {
        int arr = 0;
        uint32_t ffree = 0;
        if (c->redirected) {
            c->qn = 0;
            c->pend = 0;
            if (!l1i_lookup(c, c->next_check, pc, &f, &arr)) {
                c->pend = 1;
                c->pend_pc = pc;
                c->pend_t = f;
                f = l1i_commit(c);
            }
            c->redirected = 0;
        }
        else if (c->qn && c->qpc[0] == pc) {
            f = c->qf[0];
            arr = c->qarr[0];
            ffree = c->qfree[0];
            for (int k = 1; k < c->qn; k++) {
                c->qpc[k - 1] = c->qpc[k];
                c->qf[k - 1] = c->qf[k];
                c->qarr[k - 1] = c->qarr[k];
                c->qfree[k - 1] = c->qfree[k];
            }
            c->qn--;
        }
        else if (c->pend && c->pend_pc == pc) {
            f = l1i_commit(c);
            arr = 1;
            ffree = c->l1i_free;
        }
        else /* not the sequential path without a redirect: shouldn't happen */
            f = c->last_f + 1;
        /* A word from the SDRAM port is only taken if IF isn't stalled as it arrives:
           not while the step before is held in ID, nor before IF had that step. Else
           IF reads the L1I again when the fill has ended. */
        if (arr && c->retire && (stalled_at(c, f) || f < c->hd[0]))
            f = max_u(ffree + IREREAD, f + 1);
        if (c->qn && c->qf[0] < f + 1)
            c->qf[0] = f + 1;
        c->f_prev = f;
        if (c->qn == 0 && !c->pend)
            c->last_f = f;
        /* It moves to ID when ID is free and the pipeline doesn't hold still (a stall
           holds IF too, even with ID empty). */
        d_cur = max_u(f + 1, c->e_prev);
        while (c->retire && stalled_at(c, d_cur - 1))
            d_cur++;
        if (d_cur + 3 > cycle)
            cycle = d_cur + 3;                   /* waited in IF for the instruction */
        c->d_step = d_cur;
        /* IF checks the next one when this one moves to ID, and each one after it a
           cycle later at the earliest: a pending request timed from an earlier guess
           can't be earlier than that. */
        if (c->pend && c->pend_pc > pc && c->pend_pc - pc <= 12) {
            uint32_t n = (c->pend_pc - pc) / 4; /* n behind: not before n - 1 later */
            if (c->pend_t < d_cur + n - 1)
                c->pend_t = d_cur + n - 1;
        }
    }
    if (cls == CLS_DIV)
        cycle += 33; /* the 32 steps of the divider, and the start */
    else if (cls == CLS_DIVFP)
        cycle += 49; /* the 48 steps of the divider, and the start */
    if ((cls == CLS_DIV || cls == CLS_DIVFP) && c->mextra && !dep)
        /* the divider already counts while the step before waits in the MEM (a slow
           read, a miss): those cycles overlap the divide's steps; not when the divide
           waits for that step's own result */
        cycle = max_u(cycle - (uint32_t)c->mextra, c->retire + 1);
    if (cls == CLS_DIV || cls == CLS_DIVFP) /* but its steps only start after IF had it */
        cycle = max_u(cycle, d_cur + 3 + (cls == CLS_DIV ? 33 : 49));
    {
        /* This step enters EX when the one before enters MEM, or (for its late result)
           when that one is in WB, and not before 2 cycles after IF had it; after a
           redirect, the target goes straight through. IF goes on ahead. */
        uint32_t e_cur = !c->retire ? d_cur + 1
                       : max_u(d_cur + 1, dep ? c->retire : c->m_prev);
        uint32_t xc = cls == CLS_DIV ? 33 : cls == CLS_DIVFP ? 49 : 0;
        /* A stall holds every stage, also ID's move into an empty EX. */
        while (c->retire && stalled_at(c, e_cur - 1))
            e_cur++;
        if (e_cur + 2 + xc > cycle)
            cycle = e_cur + 2 + xc;
        if_ahead(c, pc, c->e_prev, e_cur);
        c->e_prev = e_cur;
        c->m_prev = cycle - 1;
        /* The third behind it is checked as this step enters MEM, unless the next one
           waits in ID for this step's late result. */
        if (!c->pend && c->qn == 2 &&
            !(own_dreg > 0 &&
              (sregs(next_word, classify(next_word)) & (1u << own_dreg)))) {
            queue_fixup(c, e_cur, cycle - 1);
            third_ahead(c);
        }
    }
    c->d_step = d_cur;
    c->ph_cycle = cycle;
    c->ph_dep = dep;
    c->ph_f = f;
    return c->m_prev - 1; /* its last cycle in EX, where the decision is registered */
}

/* Phase B: MEM and WB, with what the step did (Retired). Returns the retire cycle. */
uint32_t cycles_end(Cycles *c, uint32_t word, const Retired *r)
{
    int cls = classify(word);
    int mextra = 0;
    uint32_t cycle = c->ph_cycle, d_cur = c->d_step, f = c->ph_f;

    if (cls == CLS_READ && r->rregion == REGION_SDRAM)
        mextra = (int)(l1d_access(c, cycle - 1, r->raddr, 0) - (cycle - 1));
    else if (cls == CLS_WRITE && r->wregion == REGION_SDRAM)
        mextra = (int)(l1d_access(c, cycle - 1, r->waddr, 1) - (cycle - 1));
    else if (cls == CLS_READ)
        switch (r->rregion) {
        case REGION_ROM:
        case REGION_BUS:
            mextra = 3; /* the request, the answer, the slow word */
            break;
        case REGION_CPU_IO:
        case REGION_UNMAPPED:
            mextra = 1; /* the slow word */
            break;
        }
    else if (cls == CLS_WRITE && r->wregion == REGION_BUS)
        mextra = 3; /* a write over the bus waits for the answer; a write to the ROM
                       region, to a CPU-internal register or to nowhere, does not */
    else if (cls == CLS_CCACHE)
        cycle = clear_caches(c, cycle, (int)(word & 1));
    cycle += mextra;

    for (int i = 3; i > 0; i--) {
        c->hd[i] = c->hd[i - 1];
        c->he[i] = c->he[i - 1];
        c->hm[i] = c->hm[i - 1];
        c->hr[i] = c->hr[i - 1];
    }
    c->hd[0] = d_cur;
    c->he[0] = c->e_prev;
    c->hm[0] = c->m_prev;
    c->hr[0] = cycle;
    if (c->hn < 4)
        c->hn++;
    static int debug = -1;
    if (debug < 0)
        debug = getenv("B32EMU_CYCLES_DEBUG") != NULL; /* the model's state per step, on stderr */
    if (debug)
        fprintf(stderr, "pc %08x f %u d %u e %u m %u r %u | qn %d pend %d@%u ctrl %u l1i %u l1d %u sd %u\n",
                r->pc, f, d_cur, c->e_prev, c->m_prev, cycle, c->qn, c->pend, c->pend_t,
                c->ctrl_free, c->l1i_free, c->l1d_free, c->sdram_free);
    if (r->redirect != NO_REDIRECT) {
        /* Redirected in its last MEM cycle: IF's request that the controller hasn't
           taken by then is dropped; a fill it took still finishes. The target is
           checked in the cycle after. */
        pend_retime(c, cycle, cycle - 1);   /* MEM held it until its last cycle */
        if (c->pend && max_u(c->pend_t + 1, c->ctrl_free) <= cycle - 1 - DROP_SLACK)
            (void)l1i_commit(c);
        c->pend = 0;
        c->qn = 0;
        c->redirected = 1;
        c->next_check = cycle;
    }
    c->retire = cycle;
    c->word = word;
    c->cls = cls;
    c->dreg = r->dreg >= 0 ? r->dreg : 0;
    c->mextra = mextra;
    c->redirect = r->redirect;
    return cycle;
}

uint32_t cycles_step(Cycles *c, uint32_t word, const Retired *r)
{
    cycles_begin(c, word, r->pc, r->next_word);
    return cycles_end(c, word, r);
}

/* A reset at the end of cycle `at`: the pipeline is empty, the caches are walked
   again, and the cycle after it counts as cycle 0 did at the start. */
void cycles_reset(Cycles *c, uint32_t at)
{
    uint32_t sdram_free = c->sdram_free;
    int li = c->l1i_lines, ld = c->l1d_lines;

    cycles_init(c);
    c->l1i_lines = li;
    c->l1d_lines = ld;
    c->base = at + 1;
    c->ctrl_free = c->l1d_free = c->l1i_free = c->base + (uint32_t)(li > ld ? li : ld) + 1;
    c->sdram_free = max_u(sdram_free, c->base);
    c->next_check = c->base;
    c->e_prev = c->m_prev = c->f_prev = c->d_step = c->last_f = c->base;
}
