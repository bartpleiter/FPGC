/* b32objdump: the decoder, the reverse of b32as/encode.c. A word is decoded only when
   b32as would encode it back to the same word: the bits that it leaves 0 must be 0,
   and the codes must be in its tables. Anything else is not an instruction (F_BAD). */
#ifndef OBJDUMP_DECODE_H
#define OBJDUMP_DECODE_H

/* The forms, by the operands they print (see print_insn in main.c). */
enum {
    F_BAD,     /* not an instruction: printed as .dw */
    F_BARE,    /* no operands: nop, halt, reti, ccache, ccached */
    F_RRR,     /* mnem ra rb rc */
    F_NOT,     /* not ra rc */
    F_RIR,     /* mnem ra imm rc: an ALU or multiply operation with a constant */
    F_LOAD,    /* load imm rc, loadhi imm rc */
    F_READ,    /* read imm ra rc (ra: the address register, rc: the register read into) */
    F_WRITE,   /* write imm ra rc (ra: the address register, rc: the register written) */
    F_BRANCH,  /* beq ra rb offset */
    F_JUMP,    /* jump addr (absolute), jumpo offset (relative: rel is 1) */
    F_JUMPR,   /* jumpr imm rb, jumpro imm rb */
    F_SAVPC,   /* savpc imm rc */
    F_REG      /* push ra, pop ra, readintid ra */
};

/* One decoded word. Registers are 0 to 15, and -1 when the form has none. imm is the
   constant, sign-extended where b32as's field is signed (an offset, or a 16-bit constant
   of the ALU); load's constant is unsigned, as its field is. For a branch, a relative jump
   and savpc it is a byte offset from the word itself. */
typedef struct {
    int form;
    const char *mnem;
    int a, b, c;
    long imm;
    int rel;   /* F_JUMP: 1 for a relative jump (jumpo, or jump to a label) */
} Insn;

/* Decodes w into *in. Returns 1 for an instruction, 0 for a word that is not one (in->form
   is then F_BAD). */
int decode(unsigned long w, Insn *in);

#endif
