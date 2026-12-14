/* b32as, pass 2: each statement becomes its 32-bit word, now that every label is known.
   In an object, the linker fills in what isn't known yet: a label of another section or
   another file, and any absolute address. The word then has 0 in that field, and a
   relocation says what goes there. */
#include <stdarg.h>

#include "asm.h"
#include "isa.h"

static const char *kind_name(int kind) {
    return kind == REG ? "a register" : kind == NUM ? "a number" : "a label";
}

/* Check the number of operands, and their kinds: the arguments after count are the kinds
   that each operand may have, such as REG or NUM | LABEL. */
void check(const Statement *st, int count, ...) {
    va_list kinds;
    int i;
    if (st->nops != count) {
        fail(st->line, "%s needs %d operand(s), got %d", st->mnemonic, count, st->nops);
    }
    va_start(kinds, count);
    for (i = 0; i < count; i++) {
        if (!(va_arg(kinds, int) & st->ops[i].kind)) {
            fail(st->line, "operand %d of %s can't be %s", i + 1, st->mnemonic,
                 kind_name(st->ops[i].kind));
        }
    }
    va_end(kinds);
}

/* A value in a field of `bits` bits that holds a signed number. */
static unsigned long fit_signed(const Statement *st, long long value, int bits, const char *what) {
    if (value < -(1LL << (bits - 1)) || value >= (1LL << (bits - 1))) {
        fail(st->line, "%s %lld does not fit in %d bits signed", what, value, bits);
    }
    return (unsigned long)value & ((1UL << bits) - 1);
}

/* A value in a field of `bits` bits that holds an unsigned number. */
static unsigned long fit_unsigned(const Statement *st, long long value, int bits,
                                  const char *what) {
    if (value < 0 || value >= (1LL << bits)) {
        fail(st->line, "%s %lld does not fit in %d bits unsigned", what, value, bits);
    }
    return (unsigned long)value;
}

/* A constant that the CPU sign-extends to 32 bits. It may also be written as the 32-bit
   value it becomes: 0xFFFF8000 for -32768, so that write 0xFFFF8000 r0 r1 writes to that
   address. */
static unsigned long fit_extended(const Statement *st, long long value, int bits,
                                  const char *what) {
    if (value >= (1LL << 32) - (1LL << (bits - 1)) && value < (1LL << 32)) {
        value -= 1LL << 32;
    }
    return fit_signed(st, value, bits, what);
}

static void check_aligned(const Statement *st, long long value, const char *what) {
    if (value % 4) {
        fail(st->line, "%s %lld is not a multiple of 4", what, value);
    }
}

/* The value of a label operand: its address, one half of it, or with pc_relative its
   offset from the statement. In an object, the linker gives the value when it isn't known
   here: reloc then gets the relocation of this kind, and the value is 0. */
static long long label_value(Program *p, const Statement *st, const Operand *o,
                             int pc_relative, int kind, ObjReloc *reloc) {
    Symbol *s = find_symbol(o->name);
    const ObjSection *sections = p->obj.sections;
    long long address;

    if (!s && p->object) {
        s = add_symbol(o->name, 0);
        s->global = 1;
    }
    if (!s || s->is_constant || (!p->object && s->section < 0)) {
        fail(st->line, "unknown label '%s'", o->name);
    }
    if (o->addend && (pc_relative || (kind != RELOC_ABS32 && o->part == WHOLE))) {
        fail(st->line, "an addend (NAME+N) is allowed only in .dw and addr2reg");
    }
    if (p->object) {
        if (pc_relative && s->section == st->section) {
            return s->value - (long long)st->offset;
        }
        reloc->kind = kind;
        reloc->symbol = (unsigned long)s->index;
        reloc->addend = o->addend;
        return 0;
    }

    address = (long long)sections[s->section].start + s->value + o->addend;
    if (pc_relative) {
        return address - (long long)(sections[st->section].start + st->offset);
    }
    if (o->part == LOW_HALF) {
        return address & 0xFFFF;
    }
    if (o->part == HIGH_HALF) {
        return (address >> 16) & 0xFFFF;
    }
    return address;
}

/* The value of an operand that is a number or a label; see label_value. */
static long long value_of(Program *p, const Statement *st, const Operand *o, int pc_relative,
                          int kind, ObjReloc *reloc) {
    if (o->kind == LABEL) {
        return label_value(p, st, o, pc_relative, kind, reloc);
    }
    return o->value;
}

static unsigned long opcode(int opc) {
    return (unsigned long)opc << 28;
}

/* Encode one statement into its word. */
static unsigned long encode_statement(Program *p, const Statement *st, ObjReloc *reloc) {
    const char *m = st->mnemonic;
    const Operand *o = st->ops;
    unsigned long a, b, d, c16;
    long long v;
    int code;

    if (streq(m, ".dw")) {
        check(st, 1, NUM | LABEL);
        v = value_of(p, st, &o[0], 0, RELOC_ABS32, reloc);
        if (v < -(1LL << 31) || v >= (1LL << 32)) {
            fail(st->line, "%lld does not fit in 32 bits", v);
        }
        return (unsigned long)v & 0xFFFFFFFFUL;
    }

    if (streq(m, "load") || streq(m, "loadhi")) {
        int kind = o[0].part == LOW_HALF    ? RELOC_LO16
                   : o[0].part == HIGH_HALF ? RELOC_HI16
                                            : RELOC_ABS16;
        check(st, 2, NUM | LABEL, REG);
        c16 = fit_unsigned(st, value_of(p, st, &o[0], 0, kind, reloc), 16, "constant");
        d = (unsigned long)o[1].reg;
        return opcode(OPC_ARITHC) | (unsigned long)mnemonic_code(m, ALU_OPS) << 24 | c16 << 8 |
               d << 4 | d;
    }

    if (streq(m, "not")) {
        check(st, 2, REG, REG);
        a = (unsigned long)o[0].reg;
        d = (unsigned long)o[1].reg;
        return opcode(OPC_ARITH) | (unsigned long)mnemonic_code(m, ALU_OPS) << 24 | a << 8 | d;
    }

    code = mnemonic_code(m, ALU_OPS);
    if (code >= 0 || mnemonic_code(m, MULDIV_OPS) >= 0) {
        int alu = code >= 0;
        unsigned long op = (unsigned long)(alu ? code : mnemonic_code(m, MULDIV_OPS));
        check(st, 3, REG, REG | NUM, REG);
        a = (unsigned long)o[0].reg;
        d = (unsigned long)o[2].reg;
        if (o[1].kind == REG) {
            b = (unsigned long)o[1].reg;
            return opcode(alu ? OPC_ARITH : OPC_ARITHM) | op << 24 | a << 8 | b << 4 | d;
        }
        c16 = fit_extended(st, o[1].value, 16, "constant");
        return opcode(alu ? OPC_ARITHC : OPC_ARITHMC) | op << 24 | c16 << 8 | a << 4 | d;
    }

    if ((code = mnemonic_code(m, READ_OPS)) >= 0) {
        check(st, 3, NUM, REG, REG);
        c16 = fit_extended(st, o[0].value, 16, "offset");
        a = (unsigned long)o[1].reg;
        d = (unsigned long)o[2].reg;
        return opcode(OPC_READ) | c16 << 12 | a << 8 | (unsigned long)code << 4 | d;
    }

    if ((code = mnemonic_code(m, WRITE_OPS)) >= 0) {
        check(st, 3, NUM, REG, REG);
        c16 = fit_extended(st, o[0].value, 16, "offset");
        a = (unsigned long)o[1].reg;
        b = (unsigned long)o[2].reg;
        return opcode(OPC_WRITE) | c16 << 12 | a << 8 | b << 4 | (unsigned long)code;
    }

    if ((code = mnemonic_code(m, BRANCH_OPS)) >= 0) {
        check(st, 3, REG, REG, NUM | LABEL);
        v = value_of(p, st, &o[2], 1, RELOC_BRANCH16, reloc);
        check_aligned(st, v, "branch offset");
        c16 = fit_signed(st, v, 16, "branch offset");
        a = (unsigned long)o[0].reg;
        b = (unsigned long)o[1].reg;
        return opcode(OPC_BRANCH) | c16 << 12 | a << 8 | b << 4 | (unsigned long)code;
    }

    if (streq(m, "jump")) {
        /* A jump to a label is relative to the jump (o = 1), so it doesn't depend on the
           base; a jump to a number goes to that address. */
        check(st, 1, NUM | LABEL);
        if (o[0].kind == LABEL) {
            v = label_value(p, st, &o[0], 1, RELOC_JUMP27, reloc);
            return opcode(OPC_JUMP) | fit_signed(st, v, 27, "jump offset") << 1 | 1;
        }
        check_aligned(st, o[0].value, "jump address");
        return opcode(OPC_JUMP) | fit_unsigned(st, o[0].value, 27, "jump address") << 1;
    }

    if (streq(m, "jumpo")) {
        check(st, 1, NUM);
        check_aligned(st, o[0].value, "jump offset");
        return opcode(OPC_JUMP) | fit_signed(st, o[0].value, 27, "jump offset") << 1 | 1;
    }

    if (streq(m, "jumpr") || streq(m, "jumpro")) {
        check(st, 2, NUM, REG);
        c16 = fit_extended(st, o[0].value, 16, "offset");
        b = (unsigned long)o[1].reg;
        return opcode(OPC_JUMPR) | c16 << 12 | b << 4 | (streq(m, "jumpro") ? 1 : 0);
    }

    if (streq(m, "savpc")) {
        /* savpc D is savpc 0 D. With a label, the constant is the label's offset from the
           savpc, so D gets the label's address. */
        Statement two = *st;
        if (st->nops == 1) {
            memset(&two.ops[0], 0, sizeof two.ops[0]);
            two.ops[0].kind = NUM;
            two.ops[1] = st->ops[0];
            two.nops = 2;
            st = &two;
            o = two.ops;
        }
        check(st, 2, NUM | LABEL, REG);
        c16 = fit_extended(st, value_of(p, st, &o[0], 1, RELOC_SAVPC16, reloc), 16, "offset");
        d = (unsigned long)o[1].reg;
        return opcode(OPC_SAVPC) | c16 << 12 | d;
    }

    if (streq(m, "push")) {
        check(st, 1, REG);
        return opcode(OPC_PUSH) | (unsigned long)o[0].reg << 4;
    }
    if (streq(m, "pop")) {
        check(st, 1, REG);
        return opcode(OPC_POP) | (unsigned long)o[0].reg;
    }
    if (streq(m, "readintid")) {
        check(st, 1, REG);
        return opcode(OPC_INTID) | (unsigned long)o[0].reg;
    }

    if (streq(m, "halt")) {
        check(st, 0);
        return 0xFFFFFFFFUL;
    }
    if (streq(m, "reti")) {
        check(st, 0);
        return opcode(OPC_RETI);
    }
    if (streq(m, "ccache") || streq(m, "ccached")) {
        /* ccached clears only the data cache. */
        check(st, 0);
        return opcode(OPC_CCACHE) | (streq(m, "ccached") ? 1 : 0);
    }
    if (streq(m, "nop")) {
        /* or r0 r0 r0, which is the word 0. */
        check(st, 0);
        return 0;
    }

    fail(st->line, "unknown instruction '%s'", m);
    return 0;
}

/* Lay out the sections of an image from base, in the order text, rodata, data and bss. In
   an object, every section starts at 0, so the labels stay offsets. */
static void lay_out(Object *o, long long base) {
    unsigned long address = (unsigned long)base, i;
    int kind;
    for (kind = SEC_TEXT; kind <= SEC_BSS; kind++) {
        for (i = 0; i < o->nsections; i++) {
            if (o->sections[i].kind == kind) {
                o->sections[i].start = address;
                address += o->sections[i].size;
            }
        }
    }
}

/* The symbol table of an object: every label, defined in the file or not. */
static void add_symbols(Object *o) {
    int i;
    for (i = 0; i < n_labels; i++) {
        ObjSymbol *y;
        o->symbols = obj_room(o->symbols, o->nsymbols, &o->cap_symbols, sizeof *o->symbols);
        y = &o->symbols[o->nsymbols++];
        y->name = labels[i]->name;
        y->section = labels[i]->section < 0 ? OBJ_UNDEF : (unsigned long)labels[i]->section;
        y->value = (unsigned long)labels[i]->value;
        y->global = labels[i]->global;
    }
}

void encode(Program *p, long long base) {
    Object *o = &p->obj;
    unsigned long i;
    int k;

    if (!p->object) {
        lay_out(o, base);
    }
    for (i = 0; i < o->nsections; i++) {
        unsigned long bytes = o->sections[i].size / 4 * sizeof *o->sections[i].words;
        o->sections[i].words = xmalloc(bytes);
        memset(o->sections[i].words, 0, bytes);
    }
    for (k = 0; k < p->count; k++) {
        const Statement *st = &p->statements[k];
        ObjReloc reloc = {0};
        if (streq(st->mnemonic, ".zero")) {
            continue;
        }
        o->sections[st->section].words[st->offset / 4] = encode_statement(p, st, &reloc);
        if (reloc.kind) {
            reloc.section = (unsigned long)st->section;
            reloc.offset = st->offset;
            o->relocs = obj_room(o->relocs, o->nrelocs, &o->cap_relocs, sizeof *o->relocs);
            o->relocs[o->nrelocs++] = reloc;
        }
    }
    if (p->object) {
        add_symbols(o);
    }
}
