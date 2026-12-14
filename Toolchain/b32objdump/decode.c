/* b32objdump: decoding one word. The layouts are those of b32as/encode.c (and FPGC's isa.py):
   the top nibble is the class, and the mnemonic's code is in the field that the class puts
   it in. The names and codes are the table of b32as/mnem.c, opcs[], which b32as uses too. */
#include <stddef.h>

#include "decode.h"
#include "../b32as/mnem.h"

/* The mnemonic of a code in a table (the names and codes of b32as/mnem.c's opcs), or NULL. */
static const char *name_of(int table, unsigned long code) {
    int i;
    for (i = 0; i < n_opcs; i++) {
        if (opcs[i].table == table && (unsigned long)opcs[i].code == code) {
            return opcs[i].name;
        }
    }
    return NULL;
}

/* The value of the low `bits` bits of v, as a two's-complement number. */
static long sext(unsigned long v, int bits) {
    unsigned long sign = 1UL << (bits - 1);
    v &= (1UL << bits) - 1;
    return (long)(v ^ sign) - (long)sign;
}

/* Sets the form and the registers of in (registers that the form lacks are -1). */
static void set(Insn *in, int form, const char *mnem, int a, int b, int c) {
    in->form = form;
    in->mnem = mnem;
    in->a = a;
    in->b = b;
    in->c = c;
    in->imm = 0;
    in->rel = 0;
}

int decode(unsigned long w, Insn *in) {
    unsigned long top = w >> 28, op = (w >> 24) & 15;
    int ra = (int)((w >> 8) & 15), rb = (int)((w >> 4) & 15), rc = (int)(w & 15);
    unsigned long hi = (w >> 12) & 0xFFFF; /* the 16-bit field of the offset classes */
    const char *m;

    set(in, F_BAD, NULL, -1, -1, -1);
    if (w == 0) {
        set(in, F_BARE, "nop", -1, -1, -1);
        return 1;
    }
    if (w == 0xFFFFFFFFUL || w == 0x40000000UL || w == 0x70000000UL || w == 0x70000001UL) {
        m = w == 0xFFFFFFFFUL ? "halt" : w == 0x40000000UL ? "reti"
            : w == 0x70000000UL ? "ccache" : "ccached";
        set(in, F_BARE, m, -1, -1, -1);
        return 1;
    }
    switch (top) {
    case 0: /* ALU, register operands; op 7 is not */
        if (op == 7 && (w & 0x00FFF0F0UL) == 0) {
            set(in, F_NOT, "not", ra, -1, rc);
            return 1;
        }
        m = name_of(T_ALU, op);
        if (m && op != 7 && op != 12 && op != 13 && (w & 0x00FFF000UL) == 0) {
            set(in, F_RRR, m, ra, rb, rc);
            return 1;
        }
        break;
    case 1: /* ALU, constant in bits 23:8; load and loadhi have the same register twice */
        m = name_of(T_ALU, op);
        if (m && (op == 12 || op == 13)) {
            if (rb == rc) {
                set(in, F_LOAD, m, -1, -1, rc);
                in->imm = (long)((w >> 8) & 0xFFFF);
                return 1;
            }
        } else if (m && op != 7) {
            set(in, F_RIR, m, rb, -1, rc);
            in->imm = sext((w >> 8) & 0xFFFF, 16);
            return 1;
        }
        break;
    case 2: /* multiply and divide, registers */
    case 3: /* the same, with a constant */
        m = name_of(T_MULDIV, op);
        if (m && top == 2 && (w & 0x00FFF000UL) == 0) {
            set(in, F_RRR, m, ra, rb, rc);
            return 1;
        }
        if (m && top == 3) {
            set(in, F_RIR, m, rb, -1, rc);
            in->imm = sext((w >> 8) & 0xFFFF, 16);
            return 1;
        }
        break;
    case 5: /* savpc: offset, register */
        if ((w & 0x00000FF0UL) == 0) {
            set(in, F_SAVPC, "savpc", -1, -1, rc);
            in->imm = sext(hi, 16);
            return 1;
        }
        break;
    case 6: /* branch: offset, ra, rb, code (bits 3:0); the offset is a multiple of 4 */
        m = name_of(T_BRANCH, (unsigned long)rc);
        if (m && (w & 0x00003000UL) == 0) {
            set(in, F_BRANCH, m, ra, rb, -1);
            in->imm = sext(hi, 16);
            return 1;
        }
        break;
    case 8: /* jumpr, jumpro: offset, register, flag in bit 0 */
        if ((w & 0x00000F0EUL) == 0) {
            set(in, F_JUMPR, (w & 1) ? "jumpro" : "jumpr", -1, rb, -1);
            in->imm = sext(hi, 16);
            return 1;
        }
        break;
    case 9: /* jump (absolute, bit 0 clear) and jumpo (relative): 27-bit field in bits 27:1 */
        if ((w & 6UL) == 0) {
            unsigned long field = (w >> 1) & 0x7FFFFFFUL;
            set(in, F_JUMP, "jump", -1, -1, -1);
            in->rel = (int)(w & 1);
            in->imm = in->rel ? sext(field, 27) : (long)field;
            return 1;
        }
        break;
    case 0xA: /* pop */
        if ((w & 0x0FFFFFF0UL) == 0) {
            set(in, F_REG, "pop", rc, -1, -1);
            return 1;
        }
        break;
    case 0xB: /* push */
        if ((w & 0x0FFFFF0FUL) == 0) {
            set(in, F_REG, "push", rb, -1, -1);
            return 1;
        }
        break;
    case 0xC: /* readintid */
        if ((w & 0x0FFFFFF0UL) == 0) {
            set(in, F_REG, "readintid", rc, -1, -1);
            return 1;
        }
        break;
    case 0xD: /* write: offset, base, source, code (bits 3:0) */
        m = name_of(T_WRITE, (unsigned long)rc);
        if (m) {
            set(in, F_WRITE, m, ra, -1, rb);
            in->imm = sext(hi, 16);
            return 1;
        }
        break;
    case 0xE: /* read: offset, base, code (bits 7:4), destination */
        m = name_of(T_READ, (unsigned long)rb);
        if (m) {
            set(in, F_READ, m, ra, -1, rc);
            in->imm = sext(hi, 16);
            return 1;
        }
        break;
    default:
        break;
    }
    return 0;
}
