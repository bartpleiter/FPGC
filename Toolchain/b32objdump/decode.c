/* b32objdump: decoding one word, the reverse of b32as's encode.c. The opcode is in the top
   4 bits, and a mnemonic's code is in the field that its opcode puts it in. */
#include "decode.h"
#include "isa.h"
#include "util.h"

/* The low bits of v, as a two's-complement number. */
static long sign_extend(unsigned long v, int bits) {
    unsigned long sign = 1UL << (bits - 1);
    v &= (1UL << bits) - 1;
    return (long)(v ^ sign) - (long)sign;
}

/* Set the form, the mnemonic and the registers. A register that the form lacks is -1. */
static int set(Insn *in, int form, const char *mnem, int a, int b, int c, long imm) {
    in->form = form;
    in->mnem = mnem;
    in->a = a;
    in->b = b;
    in->c = c;
    in->imm = imm;
    in->rel = 0;
    return 1;
}

int decode(unsigned long w, Insn *in) {
    unsigned long op = w >> 24 & 15;
    int ra = (int)(w >> 8 & 15), rb = (int)(w >> 4 & 15), rc = (int)(w & 15);
    long constant = sign_extend(w >> 8, 16);  /* of the ALU and multiply classes */
    long offset = sign_extend(w >> 12, 16);   /* of the classes with an offset */
    const char *m;

    set(in, F_BAD, NULL, -1, -1, -1, 0);
    switch (w >> 28) {
    case OPC_ARITH:
        m = mnemonic_name(ALU_OPS, op);
        if (w == 0) {
            return set(in, F_BARE, "nop", -1, -1, -1, 0);
        }
        if (m && streq(m, "not") && (w & 0x00FFF0F0UL) == 0) {
            return set(in, F_NOT, m, ra, -1, rc, 0);
        }
        if (m && !streq(m, "not") && !streq(m, "load") && !streq(m, "loadhi") &&
            (w & 0x00FFF000UL) == 0) {
            return set(in, F_RRR, m, ra, rb, rc, 0);
        }
        break;
    case OPC_ARITHC:
        m = mnemonic_name(ALU_OPS, op);
        if (m && (streq(m, "load") || streq(m, "loadhi"))) {
            /* The register is in both fields, and the constant is unsigned. */
            if (rb == rc) {
                return set(in, F_LOAD, m, -1, -1, rc, (long)(w >> 8 & 0xFFFF));
            }
        } else if (m && !streq(m, "not")) {
            return set(in, F_RIR, m, rb, -1, rc, constant);
        }
        break;
    case OPC_ARITHM:
        m = mnemonic_name(MULDIV_OPS, op);
        if (m && (w & 0x00FFF000UL) == 0) {
            return set(in, F_RRR, m, ra, rb, rc, 0);
        }
        break;
    case OPC_ARITHMC:
        m = mnemonic_name(MULDIV_OPS, op);
        if (m) {
            return set(in, F_RIR, m, rb, -1, rc, constant);
        }
        break;
    case OPC_RETI:
        if (w == (unsigned long)OPC_RETI << 28) {
            return set(in, F_BARE, "reti", -1, -1, -1, 0);
        }
        break;
    case OPC_SAVPC:
        if ((w & 0x00000FF0UL) == 0) {
            return set(in, F_SAVPC, "savpc", -1, -1, rc, offset);
        }
        break;
    case OPC_BRANCH:
        m = mnemonic_name(BRANCH_OPS, (unsigned long)rc);
        if (m && (w & 0x00003000UL) == 0) {
            return set(in, F_BRANCH, m, ra, rb, -1, offset);
        }
        break;
    case OPC_CCACHE:
        if ((w & 0x0FFFFFFEUL) == 0) {
            return set(in, F_BARE, (w & 1) ? "ccached" : "ccache", -1, -1, -1, 0);
        }
        break;
    case OPC_JUMPR:
        if ((w & 0x00000F0EUL) == 0) {
            return set(in, F_JUMPR, (w & 1) ? "jumpro" : "jumpr", -1, rb, -1, offset);
        }
        break;
    case OPC_JUMP:
        /* The address or offset is in bits 27:1, and bit 0 makes it relative. */
        if ((w & 6UL) == 0) {
            set(in, F_JUMP, "jump", -1, -1, -1, (long)(w >> 1 & 0x7FFFFFFUL));
            in->rel = (int)(w & 1);
            if (in->rel) {
                in->imm = sign_extend(w >> 1, 27);
            }
            return 1;
        }
        break;
    case OPC_POP:
        if ((w & 0x0FFFFFF0UL) == 0) {
            return set(in, F_REG, "pop", rc, -1, -1, 0);
        }
        break;
    case OPC_PUSH:
        if ((w & 0x0FFFFF0FUL) == 0) {
            return set(in, F_REG, "push", rb, -1, -1, 0);
        }
        break;
    case OPC_INTID:
        if ((w & 0x0FFFFFF0UL) == 0) {
            return set(in, F_REG, "readintid", rc, -1, -1, 0);
        }
        break;
    case OPC_WRITE:
        m = mnemonic_name(WRITE_OPS, (unsigned long)rc);
        if (m) {
            return set(in, F_WRITE, m, ra, -1, rb, offset);
        }
        break;
    case OPC_READ:
        m = mnemonic_name(READ_OPS, (unsigned long)rb);
        if (m) {
            return set(in, F_READ, m, ra, -1, rc, offset);
        }
        break;
    case OPC_HALT:
        if (w == 0xFFFFFFFFUL) {
            return set(in, F_BARE, "halt", -1, -1, -1, 0);
        }
        break;
    }
    return 0;
}
