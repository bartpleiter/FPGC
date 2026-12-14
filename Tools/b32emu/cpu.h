/* b32emu: the B32P4 machine and one step. No I/O here. */
#ifndef B32EMU_CPU_H
#define B32EMU_CPU_H

#include <stddef.h>
#include <stdint.h>

#include "cycles.h"
#include "devices.h"

/* The regions of an address, as cpu_memory_map, for the cycle model. */
#define REGION_SDRAM 0
#define REGION_ROM 1    /* 0x04000000 to 0x04FFFFFF: over the bus for data reads */
#define REGION_BUS 2    /* 0x04100000 to 0x07FFFFFF, 0xFFFF8000 to 0xFFFFFF7F */
#define REGION_CPU_IO 3
#define REGION_UNMAPPED 4

#define SDRAM_BASE 0x00000000u
#define SDRAM_SIZE (64u * 1024u * 1024u)
#define ROM_BASE 0x04000000u
#define ROM_SIZE 4096u
#define IO_BASE 0xFFFF8000u
#define IO_SIZE 0x7F00u
#define CPU_IO_BASE 0xFFFFFF00u
#define CPU_IO_SIZE 0x14u
#define INTERRUPT_VECTOR 4u
#define NUM_INTERRUPTS 6
#define NO_REDIRECT 0xFFFFFFFFu

#define STACK_DEPTH 256

typedef struct {
    uint32_t r[16];        /* r[0] is always 0 */
    uint32_t pc;
    uint32_t written;      /* bit n: register n written since reset (bit 0 always set) */
    int strict;            /* 1 unless --hardware */
    int halted;
    uint8_t *sdram;        /* 64 MiB at 0x00000000, zeroed (calloc) */
    uint8_t *sdram_set;    /* --uninit: bit per SDRAM byte, set once written; NULL without */
    int uninit_left;       /* --uninit: reads of unwritten bytes still to report */
    Devices *devices;      /* the device bridge from 0xFFFF8000, NULL unless --devices */
    uint8_t rom[ROM_SIZE]; /* at 0x04000000, read-only for the program */
    /* The CPU-internal I/O registers at 0xFFFFFF00, as plain storage. */
    uint32_t pc_backup;
    uint8_t sp;            /* 8 bits */
    uint32_t stack[STACK_DEPTH]; /* the hardware stack, indexed by sp */
    int cycles_on;         /* 1 with --cycles: count the retire cycles */
    uint8_t *io_ram;       /* the I/O region as RAM that starts at 0, NULL unless --io-ram */
    int n_events;          /* the illegal events of the current step */
    int events[8];         /* their kinds (1 ILLEGAL_INSTRUCTION, ..., 6 STACK_UNDERFLOW) */
    int int_enable;        /* 1 bit */
    int enabled_before_write; /* the INT_ENABLE before the write of the previous step */
    uint8_t pending;       /* bit n-1 is set when interrupt n is pending */
    int int_id;            /* the number of the last interrupt taken */
    uint32_t err_flags;    /* the error register (hardware mode), as b32sim's err_status */
    uint8_t err_first;     /* first error kind since reset, 0 if none */
    uint32_t err_pc;       /* the pc of the first error */
    char error[160];       /* set when a step stops the machine */
    /* With --cycles: the interrupt inputs' rising edges, in cycles (the end of the cycle
       the input goes high), sorted; irq_i is the next one not yet pending. */
    const uint32_t *irq_at;
    const uint8_t *irq_bits;
    int irq_n, irq_i;
    /* With --cycles: the cycle the current INT_ENABLE is visible from (the retire of
       the step that changed it), the value before, and the current step's EX cycle. */
    uint32_t enable_since, cur_e;
    int enable_old, enable_at_start;
    Cycles cycles;         /* the cycle model, as far as the last retired step (last:
                              it's large, and the step without --cycles never uses it) */
} Machine;

typedef struct Retired {   /* one retired instruction: one line of the trace */
    uint32_t pc, word;
    int dreg;              /* -1: no register written; else the register number */
    uint32_t dval;
    int wenable;           /* -1: no memory write; else the byte enables */
    uint32_t waddr, wdata; /* the word address and data of the memory write */
    uint32_t push, pop;    /* the word pushed or popped */
    int pushpop;           /* -1: neither; 1: push; 2: pop */
    int interrupt;         /* -1: none; else the number taken in this step */
    uint32_t redirect;     /* NO_REDIRECT: none; else the new pc (shown as "-> pc") */
    int rregion;           /* -1: no read; else the region of the read (REGION_*) */
    int wregion;           /* -1: no write; else the region of the write (REGION_*) */
    uint32_t raddr;        /* the address of the read, before aligning */
    uint32_t next_word;    /* with cycles: the word at pc + 4 (IF fetches it next), else 0 */
} Retired;

void machine_init(Machine *m, int strict);   /* power-up: everything clear, pc = 0x04000000 */
void machine_reset(Machine *m);   /* the reset input (rule 2.25): keeps registers, stack and errors */
void request_interrupt(Machine *m, int number); /* a rising edge on interrupt input 1 to 6 */
int machine_step(Machine *m, Retired *out);  /* 0: retired; -1: stopped with m->error */
long machine_run(Machine *m, long max_steps); /* the plain loop: the steps
                                                 retired; m->error or m->halted say why it
                                                 stopped */
uint32_t err_status(const Machine *m);

#endif
