/* B32P4's instruction set, as b32as encodes it and b32objdump decodes it. */
#ifndef B32_ISA_H
#define B32_ISA_H

/* The opcodes, in bits 31:28 of an instruction. */
enum {
    OPC_ARITH,
    OPC_ARITHC,
    OPC_ARITHM,
    OPC_ARITHMC,
    OPC_RETI,
    OPC_SAVPC,
    OPC_BRANCH,
    OPC_CCACHE,
    OPC_JUMPR,
    OPC_JUMP,
    OPC_POP,
    OPC_PUSH,
    OPC_INTID,
    OPC_WRITE,
    OPC_READ,
    OPC_HALT
};

/* The tables of mnemonics whose code goes in a field of their opcode. The ALU and the
   multiply and divide operations go in the field op, the read and write sizes in the field
   size. A branch's code is its condition times 2, plus 1 for a signed comparison. */
enum { ALU_OPS, MULDIV_OPS, READ_OPS, WRITE_OPS, BRANCH_OPS };

typedef struct {
    const char *name;
    int table;
    int code;
} Mnemonic;

extern const Mnemonic mnemonics[];
extern const int n_mnemonics;

/* The code of a mnemonic in a table, or -1 when it isn't in that table. */
int mnemonic_code(const char *name, int table);

/* The mnemonic of a code in a table, or NULL when the table has no such code. */
const char *mnemonic_name(int table, unsigned long code);

#endif
