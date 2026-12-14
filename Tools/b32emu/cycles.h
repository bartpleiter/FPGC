/* The cycle model of B32P4: one call per retired step, with the instruction word and
   the step's Retired, and it returns the cycle in which the step retires, as the RTL
   testbench's trace writes it (the first instruction retires in cycle 4). The step
   only tells it what it did. No allocation; when the machine counts no
   cycles, the step does not call it. */
#ifndef B32EMU_CYCLES_H
#define B32EMU_CYCLES_H

#include <stdint.h>

/* The default and the most an option may ask for: the lines of each L1 cache. */
#define CYCLES_LINES 128
#define CYCLES_MAX_LINES 1024

struct Retired; /* from cpu.h */

typedef struct {
    uint32_t retire;   /* the cycle the last step retired in, 0 before the first */
    uint32_t word;     /* the instruction word of the last step */
    int cls;           /* its class (CLS_*) */
    int dreg;          /* the register it wrote, 0 if none */
    int mextra;        /* the extra cycles it waited in the MEM (0 if none) */
    uint32_t redirect; /* NO_REDIRECT, or the target */
    /* The caches and SDRAM, in absolute cycles. */
    int l1i_lines, l1d_lines; /* the lines of each cache, up to CYCLES_MAX_LINES */
    int perfect_caches;   /* every SDRAM access hits the L1 caches (--perfect-caches) */
    uint32_t l1d_line[CYCLES_MAX_LINES]; /* the line (address bits [25:5]) each L1D entry holds */
    uint8_t l1d_valid[CYCLES_MAX_LINES], l1d_dirty[CYCLES_MAX_LINES];
    uint32_t ctrl_free;    /* the first cycle the cache controller is idle again */
    uint32_t l1d_free;     /* the first cycle l1d_writing is 0 again */
    uint32_t l1d_wstart, l1i_wstart; /* the first cycle l1d_writing, l1i_writing is 1 */
    uint32_t sdram_free;   /* the first cycle the SDRAM model can see a request */
    uint32_t fill_line;    /* the line of the last L1D fill, and the cycle its words */
    uint32_t fill_first;   /* start arriving and the word they start at (early restart) */
    uint32_t fill_word0;
    uint32_t l1i_line[CYCLES_MAX_LINES]; /* the L1I's entries */
    uint8_t l1i_valid[CYCLES_MAX_LINES];
    uint32_t l1i_free;     /* the first cycle l1i_writing is 0 again */
    uint32_t ifill_line, ifill_first, ifill_word0; /* the last L1I fill */
    /* IF, which runs ahead: it fetches sequentially from the last redirect's target. */
    int qn;                /* the instructions fetched ahead (0 to 3): their pc, the */
    uint32_t qpc[3], qf[3]; /* cycle IF had each (or its word arrived, if qarr), and */
    int qarr[3];           /* the end of the fill it came from (l1i_free then) */
    uint32_t qfree[3];
    int pend;              /* a miss of IF whose request the controller hasn't taken */
    uint32_t pend_pc, pend_t; /* its pc, and the cycle the request was set */
    uint32_t last_f;       /* the cycle IF had the last instruction it fetched */
    uint32_t e_prev;       /* the cycle the last step entered EX */
    uint32_t m_prev;       /* the cycle the last step entered MEM */
    uint32_t f_prev;       /* the cycle IF had the last step */
    uint32_t d_step;       /* the current step's cycle in ID (for MEM's requests) */
    uint32_t hd[4], he[4], hm[4], hr[4]; /* the last steps' cycles in ID, EX, MEM, WB */
    int hn;                /* how many of them there are (up to 4), newest first */
    uint32_t next_check;   /* after a redirect: the cycle IF checks the target */
    int redirected;        /* the last step redirected (or none yet) */
    uint32_t base;         /* the first cycle after the last reset (0 at the start) */
    uint32_t ph_cycle, ph_f; /* between cycles_begin and cycles_end */
    int ph_dep;
} Cycles;

void cycles_init(Cycles *c);
void cycles_set_lines(Cycles *c, int l1i, int l1d); /* the options' sizes (cycles.c) */
uint32_t cycles_step(Cycles *c, uint32_t word, const struct Retired *r);
/* The same in two phases, for interrupts: cycles_begin returns the step's last cycle in
   EX (where the CPU decides to take an interrupt), cycles_end the retire cycle. */
uint32_t cycles_begin(Cycles *c, uint32_t word, uint32_t pc, uint32_t next_word);
uint32_t cycles_end(Cycles *c, uint32_t word, const struct Retired *r);
/* A reset at the end of cycle `at` (the RTL testbench's reset_at). */
void cycles_reset(Cycles *c, uint32_t at);

#endif
