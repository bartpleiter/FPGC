/* The mnemonics of the table-coded instructions, shared by b32as (encode.c) and b32objdump
   (decode.c). mnem.c has the table; both look the names up in it. */
#ifndef B32AS_MNEM_H
#define B32AS_MNEM_H

/* The tables a mnemonic's code is in: ALU operations (ARITH, ARITHC, the field "op");
   multiply and divide (ARITHM, ARITHMC); READ and WRITE sizes (the field "size"); branches
   (the field "cond" in bits 3:1 and "s" in bit 0, so the code is cond*2+s). */
enum { T_ALU, T_MULDIV, T_READ, T_WRITE, T_BRANCH };

/* Every mnemonic of the tables above, with its table and code, grouped by its first
   letter: the names that start with c are opcs[opc_lo[c] .. opc_lo[c + 1]). n_opcs is the
   number of entries of opcs. */
struct Opc {
    const char *name;
    int table;
    int code;
};

extern const struct Opc opcs[];
extern const int n_opcs;
extern const int opc_lo[129];

#endif
