/* mir.h: the machine IR. emit.c builds each function's instructions as MIR:
 * first in virtual registers, with frame objects and pseudos, and after the
 * passes in physical registers; the printer writes them, the dump (--mir)
 * prints them, the verifier checks them. */
#ifndef B32CC_MIR_H
#define B32CC_MIR_H

#include "b32cc.h"
#include <stdio.h>

/* an operand: a kind and a value (the number in v, a label's name in str, a
 * block in blk, a frame object's byte offset in off) */
typedef enum MOKind {
    MO_PREG,  /* a physical register r0-r15; v is the number */
    MO_VREG,  /* a virtual register, from 0; v is the number */
    MO_IMM,   /* a 32-bit number; v is the number */
    MO_SYM,   /* a label: C_x, or a local label; str is the name */
    MO_BLOCK, /* a block of this function; blk is the block */
    MO_FRAME, /* a frame object; v is the object, off the byte offset */
} MOKind;

typedef struct MOperand {
    MOKind kind;
    int v;
    int off;
    const char *str;
    struct MBlock *blk;
} MOperand;

/* the roles an operand of a table row can have */
typedef enum MRole {
    MR_READ,   /* a register that is read */
    MR_WRITE,  /* a register that is written */
    MR_SRC,    /* a register or an immediate that is read */
    MR_IMM,    /* an immediate */
    MR_LABEL,  /* a label */
    MR_BLOCK,  /* a block */
    MR_TARGET, /* a label or a block: a jump's target, or a byte offset from the instruction */
    MR_OFF,    /* an offset: an immediate, or a frame object (the base is the next register) */
    MR_FRAME,  /* a frame object (its offset plus the operand's, from fp) */
    MR_COPY,   /* a register (physical or virtual) or a frame object: a copy's operand */
} MRole;

/* one opcode per B32P4 instruction b32cc emits, plus a local label (the
 * loops of IR_MEMCPY and IR_ZERO) and the pseudos */
typedef enum MOp {
    M_LABEL,
    M_ADD, M_SUB, M_MULTS, M_MULTUHI, M_DIVS, M_DIVU, M_MODS, M_MODU,
    M_AND, M_OR, M_XOR, M_NOT, M_SHIFTL, M_SHIFTR, M_SHIFTRS, M_SLT, M_SLTU,
    M_READ, M_READB, M_READBU, M_READH, M_READHU,
    M_WRITE, M_WRITEB, M_WRITEH,
    M_LOAD32, M_ADDR2REG, M_SAVPC, M_JUMP, M_JUMPR, M_BEQ, M_BNE, M_HALT,
    /* the branches that compare two registers; the frame pass emits them */
    M_BLT, M_BLE, M_BGT, M_BGE, M_BLTS, M_BLES, M_BGTS, M_BGES,
    /* the pseudos: the frame pass gives their operands their numbers */
    M_ADDR,   /* the address of a frame object's bytes, in the destination */
    M_COPY,   /* a word from its second operand to its first, via their homes */
    M_EQ, M_NE, M_LES, M_LEU, /* two instructions each, the destination as the temporary */
    M_SEXT, M_ZEXT, /* two each: the shift in the third operand, 0 the byte's and */
    M_MEMCPY, M_ZERO, /* n units of u bytes, r2 to r1 (r1 only); expand numbers the loop */
    M_CALL,   /* the call by name, to the label operand (savpc + jump) */
    M_CALLI,  /* the indirect call, the address in r1 (savpc + jumpr) */
    M_RET,    /* the epilogue, the return value in r1 (and r2 for the high word) */
    M_BR, M_ARG, M_ARGADDR, /* branch on r1; the i-th argument word; the arguments' address */
    /* the compare-and-branch pseudos: m_brXX a b T F, four operands, taken by isel's fused compare */
    M_BREQ, M_BRNE, M_BRLTS, M_BRLES, M_BRLTU, M_BRLEU
} MOp;

/* the opcode table: the mnemonic and, per operand, its role, in assembly
 * order; is_pseudo, and the implicit registers (of a call) */
typedef struct MOpInfo {
    const char *mnemonic;
    MRole role[4]; /* a fourth operand (the pseudos m_brXX) */
    int n_op;
    int is_pseudo;
    int imp_reads;  /* the physical registers read implicitly, a bit mask */
    int imp_writes; /* the physical registers written implicitly, a bit mask */
} MOpInfo;

extern const MOpInfo mops[];

/* where an
 * instruction came from. RC_INPUT: the vreg and home-form operands the
 * instruction had at isel's output, in rec_n entries (pos the operand's place,
 * v the vreg, w: it writes v there); RC_LOAD: an inserted load of v's home
 * into a register operand; RC_STORE: an inserted store from a register operand
 * into v's home, holding val's value (val is v, except the trivial
 * allocator's copy, whose store holds the source's value); RC_COPY: an
 * inserted register-to-register copy. Only built under --ra-check; the field
 * rides along instruction copies (*n = *i), so each pass inherits it. */
enum { RC_INPUT = 0, RC_LOAD, RC_STORE, RC_COPY };
typedef struct REC {
    int kind;
    int val;    /* RC_STORE: the vreg whose value the register holds */
    int n;      /* RC_INPUT: the entries below */
    int pos[4];
    int v[4];
    unsigned char w[4]; /* 1: the operand writes its vreg */
} REC;

/* an instruction: an opcode and up to four operands, in assembly order */
typedef struct MInst {
    int op; /* MOp */
    MOperand o[4]; /* the fourth is the pseudos' second target */
    int n_op;
    struct MInst *next;
    struct REC *rec; /* --ra-check's provenance, NULL unless built */
} MInst;

/* a block: a label and its instructions; the blocks are in output order,
 * control may fall through from one block to the next; the first block is
 * the entry, its label the C_name line (the prologue) */
typedef struct MBlock {
    char *label;
    int addr; /* the block's address in words, an upper bound: the lowering only shrinks */
    int bidx; /* the block's index in its function, set by ra_build before any lookup */
    MInst *first, **last;
    struct MBlock *next;
} MBlock;

/* a frame object: a home (a virtual register's word) or an IR slot in the frame;
 * the frame pass gives it its offset from fp */
typedef struct FrameObj {
    int off; /* from fp; the frame pass sets it */
    int size; /* the slot's bytes, a home's word */
    int align;
} FrameObj;

/* the function's frame: its objects (the homes in the order of their virtual
 * registers, then the IR's slots in order) and the whole frame's size (from
 * fp down to sp). isel makes the objects; the frame pass sets off and size.
 * saves: the r8-r11 registers the body uses, saved in words after the slots
 * (objs[savebase + s]) and restored on the return (step 5) */
struct Frame {
    FrameObj *objs;
    int nobjs;
    int size;
    int saves[4];
    int nsaves;
    int savebase;
};

/* the function: its name, its blocks in order, its frame objects, the number
 * of virtual registers, and what frame lowering needs: the IR function's
 * parameters, is_variadic, the most argument words of a call */
/* an MO_SYM string the function owns once; operand copies share the
 * pointer, and mfunc_free frees the list. */
struct MSym { char *s; struct MSym *next; };

typedef struct MFunc {
    const char *name;
    MBlock *first, **last;
    struct Frame *frame;
    int nvregs;
    int nparams;
    const int *params;
    int is_variadic;
    int maxargs;
    struct MSym *syms;
} MFunc;

/* the operands' constructors */
MOperand mop_preg(int n);
MOperand mop_vreg(int n);
MOperand mop_imm(int v);
MOperand mop_sym(const char *s);
const char *msym(MFunc *f, char *s); /* intern s into f, taking ownership */
MOperand mop_frame(int obj, int off);
MOperand mop_block(MBlock *b);

/* the building; an MO_SYM operand's string is shared by every copy of the operand
 * and never freed (b32cc is a short-lived process) */
MFunc *mfunc_new(const char *name);
void mfunc_free(MFunc *f);
MBlock *mfunc_block(MFunc *f, const char *label);
MInst *mfunc_inst0(MBlock *b, MOp op);
MInst *mfunc_inst1(MBlock *b, MOp op, MOperand o1);
MInst *mfunc_inst2(MBlock *b, MOp op, MOperand o1, MOperand o2);
MInst *mfunc_inst3(MBlock *b, MOp op, MOperand o1, MOperand o2, MOperand o3);
MInst *mfunc_inst4(MBlock *b, MOp op, MOperand o1, MOperand o2, MOperand o3, MOperand o4);

/* the memory rule: a pass that rewrites a block builds a fresh instruction list and swaps it
 * into the block (mlist_swap), which frees the old list's instruction structs; no pass
 * frees an operand, and an MO_SYM operand's string is shared by every copy and never freed */
typedef struct MList {
    MInst *first, **last;
} MList;

void mlist_init(MList *l);
void mlist_append(MList *l, MInst *i);
MInst *mlist_inst0(MList *l, MOp op);
MInst *mlist_inst1(MList *l, MOp op, MOperand o1);
MInst *mlist_inst2(MList *l, MOp op, MOperand o1, MOperand o2);
MInst *mlist_inst3(MList *l, MOp op, MOperand o1, MOperand o2, MOperand o3);
void mlist_swap(MBlock *b, MList *l);

/* the printer: each instruction as today's assembly -- four spaces, the
 * mnemonic, the operands separated by single spaces; registers as rN (vN in
 * the dump), a block as its label line L<id>: */
void mir_print(const MFunc *f, FILE *out);

/* the dump: --mir prints the MIR of every function after the last pass that
 * ran (normally expand), per function, in the printer's form */
void mir_dump(IrProgram *prog, const char *after, FILE *out);

/* --no-verify: set by b32cc's option handling, the verifier then runs not */
extern int mir_no_verify;

/* the verifier: runs after every pass unless --no-verify; stops b32cc on the
 * first problem. It checks that every operand's kind fits the table's role,
 * that every block operand names a block of this function, and that no
 * virtual register is left after ralloc, no frame object after frame, and no
 * pseudo after expand. */
void mir_verify(const MFunc *f, const char *pass);

/* the back-end passes, in
 * order, the verifier after each (unless --no-verify): isel (IR to MIR, b32cc/isel.c),
 * ralloc (the allocator, b32cc/ra.c), frame and expand (b32cc/frame.c) */
MFunc *isel_func(const IrFunc *f);
void frame_func(MFunc *f);
void expand_func(MFunc *f);

/* the allocator (the only one) -- colours, spills, rewrites */
void ra_graph(MFunc *f);

/* the scheduler after ralloc, hiding the late-result stalls
 * (b32cc/sched.c); --sched turns it on */
void sched_func(MFunc *f);
extern int mir_sched;

/* --ra-dump: the graph on stderr, per function */
extern int mir_ra_dump;

/* --ra-check builds the provenance records (mir_ra_record,
 * after isel) and checks them after ralloc (and mir_ra_patch for --ra-fault, mir_ra_run checks after ralloc, dies on the first
 * problem); --ra-fault=TYPE:N patches the Nth operand (mir_ra_fault) */
extern int mir_ra_check;
extern const char *mir_ra_fault;
REC *rec_new(int kind);
void mir_ra_record(MFunc *f);
void mir_ra_patch(MFunc *f);
void mir_ra_run(MFunc *f);


#endif
