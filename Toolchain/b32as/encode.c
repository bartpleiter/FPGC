/* b32as, pass 2 (encoding): each statement becomes its 32-bit word, now that every label
   is known. The field layouts are those of FPGC's isa.py. In an object (-c), a label the
   file does not place, or an absolute address, is left for the linker: the word is 0 and
   a relocation says what to put there. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "asm.h"
#include "mnem.h"

/* The unit being encoded, whether it is an object, and the relocation that the statement
   being encoded needs (rel_kind 0: none, and rel_sym is the symbol it names). */
static Unit *unit;
static int as_object;
static int rel_kind;
static Sym *rel_sym;
static long long rel_addend;

/* The code of the mnemonic at index oi of opcs (from find_opc) when it is in table t, or -1. */
static int code_in(int oi, int t) {
    return oi >= 0 && opcs[oi].table == t ? opcs[oi].code : -1;
}

/* The index in opcs of a mnemonic, or -1. Only the names that start with its first letter
   are compared (the mnemonics are unique). */
static int find_opc(const char *name) {
    unsigned int c = (unsigned char)name[0];
    int i, end;
    if (c >= 128) {
        return -1;
    }
    end = opc_lo[c + 1];
    for (i = opc_lo[c]; i < end; i++) {
        if (streq(opcs[i].name, name)) {
            return i;
        }
    }
    return -1;
}

/* The address of a statement's word in the image, or its offset in its section (in an
   object, where the sections start at 0). */
static long long word_at(const Stmt *st) {
    return (long long)unit->obj.sections[st->sec].start + (long long)st->off;
}

/* The value of a label operand of st: its address, or one half of it. With pcrel the field
   holds the offset from the statement's own word instead (branches, jump, savpc). In an
   object, the linker must set the value when the label is not in this section (or is not
   in this file at all) or when the address is absolute: then the relocation `kind` is
   recorded and the field is 0. */
static long long label_value(const Stmt *st, const Operand *o, int pcrel, int kind) {
    Sym *s = o->sym ? o->sym : sym_find(o->name);
    long long addr;
    if (!s && as_object) {
        s = sym_add(o->name, SYM_LABEL, 0);
        s->global = 1;
    }
    if (!s || s->kind != SYM_LABEL || (!as_object && s->section == SYM_NO_SECTION)) {
        fail(st->line, "unknown label");
    }
    /* An addend is allowed only where a word takes the label's address: .dw, and the two
       halves of addr2reg (a part other than PART_ADDR). */
    if (o->addend && (pcrel || (kind != RELOC_ABS32 && o->part == PART_ADDR))) {
        fail(st->line, "an addend (NAME+N) is allowed only in .dw and addr2reg");
    }
    if (as_object) {
        if (pcrel && s->section == st->sec) {
            return s->value - (long long)st->off;
        }
        rel_kind = kind;
        rel_sym = s;
        rel_addend = o->addend;
        return 0;
    }
    addr = (long long)unit->obj.sections[s->section].start + s->value + o->addend;
    if (pcrel) {
        return addr - word_at(st);
    }
    if (o->part == PART_LOW) {
        return addr & 0xFFFF;
    }
    if (o->part == PART_HIGH) {
        return (addr >> 16) & 0xFFFF;
    }
    return addr;
}

/* The relocation kind of a `load` or `loadhi` with a label: loadhi gives the high half,
   addr2reg's first word (PART_LOW) the low half, and a plain `load Label` the whole 16 bits
   (ABS16, which the linker rejects above 0xFFFF). */
static int load_kind(const char *m, const Operand *o) {
    if (SAME(m, "loadhi")) {
        return RELOC_HI16;
    }
    if (o->part == PART_LOW) {
        return RELOC_LO16;
    }
    return RELOC_ABS16;
}

/* A value in a signed field of `bits` bits, as its raw bits. */
static unsigned long fit_signed(const Stmt *st, long long v, int bits) {
    long long lim = 1LL << (bits - 1);
    if (v < -lim || v >= lim) {
        fail(st->line, "a value does not fit in its field");
    }
    return (unsigned long)v & ((1UL << bits) - 1); /* bits < 32: the low bits of v */
}

/* A value in an unsigned field of `bits` bits. */
static unsigned long fit_unsigned(const Stmt *st, long long v, int bits) {
    if (v < 0 || v >= (1LL << bits)) {
        fail(st->line, "a value does not fit in its field");
    }
    return (unsigned long)v;
}

/* A constant that the CPU sign-extends to 32 bits. It may also be written as the 32-bit
   value it becomes (0xFFFF8000 for -32768). */
static unsigned long fit_extended(const Stmt *st, long long v, int bits) {
    if (v >= (1LL << 32) - (1LL << (bits - 1)) && v < (1LL << 32)) {
        v -= 1LL << 32;
    }
    if (v < -(1LL << (bits - 1)) || v >= (1LL << (bits - 1))) {
        fail(st->line, "a value does not fit in its field");
    }
    return (unsigned long)v & ((1UL << bits) - 1);
}

/* An offset that must be a multiple of 4. */
static void check_aligned(const Stmt *st, long long v) {
    if (v & 3) {
        fail(st->line, "an offset is not a multiple of 4");
    }
}

/* Check the number and the kinds of operands. want[i] is the K_* mask for operand i. */
void check_operands(int line, const char *mnem, const Operand *ops, int nops,
                    const int *want, int count) {
    int i;
    char msg[200];
    if (nops != count) {
        snprintf(msg, sizeof msg, "%s needs %d operand(s), got %d", mnem, count, nops);
        fail(line, msg);
    }
    for (i = 0; i < count; i++) {
        int bit = ops[i].kind == OP_REG ? K_REG : ops[i].kind == OP_INT ? K_INT : K_LABEL;
        if (!(want[i] & bit)) {
            snprintf(msg, sizeof msg, "operand %d of %s has the wrong kind", i + 1, mnem);
            fail(line, msg);
        }
    }
}

/* Encode one statement into its word. */
static unsigned long encode_stmt(const Stmt *st) {
    const char *m = st->mnem;
    const Operand *o = st->ops;
    int line = st->line;
    int code, alu, md, oi;
    long long v;
    unsigned long c16;

    if (SAME(m, ".dw")) {
        CHECK(line, m, o, st->nops, K_INT | K_LABEL);
        v = o[0].kind == OP_LABEL ? label_value(st, &o[0], 0, RELOC_ABS32) : o[0].value;
        if (v < -(1LL << 31) || v >= (1LL << 32)) {
            fail(line, "the value does not fit in 32 bits");
        }
        return (unsigned long)v & 0xFFFFFFFFUL;
    }

    oi = find_opc(m);
    if (SAME(m, "load") || SAME(m, "loadhi")) {
        CHECK(line, m, o, st->nops, K_INT | K_LABEL, K_REG);
        if (o[0].kind == OP_LABEL) {
            v = label_value(st, &o[0], 0, load_kind(m, &o[0]));
        } else {
            v = o[0].value;
        }
        c16 = fit_unsigned(st, v, 16);
        code = code_in(oi, T_ALU);
        return (1UL << 28) | ((unsigned long)code << 24) | (c16 << 8) |
               ((unsigned long)o[1].reg << 4) | (unsigned long)o[1].reg;
    }

    if (SAME(m, "not")) {
        CHECK(line, m, o, st->nops, K_REG, K_REG);
        return (7UL << 24) | ((unsigned long)o[0].reg << 8) | (unsigned long)o[1].reg;
    }

    alu = code_in(oi, T_ALU);
    md = alu >= 0 ? -1 : code_in(oi, T_MULDIV);
    if (alu >= 0 || md >= 0) {
        int is_alu = alu >= 0;
        int op = is_alu ? alu : md;
        CHECK(line, m, o, st->nops, K_REG, K_REG | K_INT, K_REG);
        if (o[1].kind == OP_REG) {
            unsigned long opc = is_alu ? 0UL : 2UL;
            return (opc << 28) | ((unsigned long)op << 24) | ((unsigned long)o[0].reg << 8) |
                   ((unsigned long)o[1].reg << 4) | (unsigned long)o[2].reg;
        }
        c16 = fit_extended(st, o[1].value, 16);
        return ((is_alu ? 1UL : 3UL) << 28) | ((unsigned long)op << 24) | (c16 << 8) |
               ((unsigned long)o[0].reg << 4) | (unsigned long)o[2].reg;
    }

    if ((code = code_in(oi, T_READ)) >= 0) {
        CHECK(line, m, o, st->nops, K_INT, K_REG, K_REG);
        c16 = fit_extended(st, o[0].value, 16);
        return (0xEUL << 28) | (c16 << 12) | ((unsigned long)o[1].reg << 8) |
               ((unsigned long)code << 4) | (unsigned long)o[2].reg;
    }

    if ((code = code_in(oi, T_WRITE)) >= 0) {
        CHECK(line, m, o, st->nops, K_INT, K_REG, K_REG);
        c16 = fit_extended(st, o[0].value, 16);
        return (0xDUL << 28) | (c16 << 12) | ((unsigned long)o[1].reg << 8) |
               ((unsigned long)o[2].reg << 4) | (unsigned long)code;
    }

    if ((code = code_in(oi, T_BRANCH)) >= 0) {
        CHECK(line, m, o, st->nops, K_REG, K_REG, K_INT | K_LABEL);
        v = o[2].kind == OP_LABEL ? label_value(st, &o[2], 1, RELOC_BRANCH16) : o[2].value;
        check_aligned(st, v);
        c16 = fit_signed(st, v, 16);
        return (6UL << 28) | (c16 << 12) | ((unsigned long)o[0].reg << 8) |
               ((unsigned long)o[1].reg << 4) | (unsigned long)code;
    }

    if (SAME(m, "jump")) {
        CHECK(line, m, o, st->nops, K_INT | K_LABEL);
        if (o[0].kind == OP_LABEL) {
            /* PC-relative, so it doesn't depend on the base. */
            c16 = fit_signed(st, label_value(st, &o[0], 1, RELOC_JUMP27), 27);
            return (9UL << 28) | (c16 << 1) | 1UL;
        }
        check_aligned(st, o[0].value);
        c16 = fit_unsigned(st, o[0].value, 27);
        return (9UL << 28) | (c16 << 1);
    }

    if (SAME(m, "jumpo")) {
        CHECK(line, m, o, st->nops, K_INT);
        check_aligned(st, o[0].value);
        c16 = fit_signed(st, o[0].value, 27);
        return (9UL << 28) | (c16 << 1) | 1UL;
    }

    if (SAME(m, "jumpr") || SAME(m, "jumpro")) {
        CHECK(line, m, o, st->nops, K_INT, K_REG);
        c16 = fit_extended(st, o[0].value, 16);
        return (8UL << 28) | (c16 << 12) | ((unsigned long)o[1].reg << 4) |
               (SAME(m, "jumpro") ? 1UL : 0UL);
    }

    if (SAME(m, "savpc")) {
        /* savpc D is savpc 0 D. With a label, the offset is the label's from this word. */
        Operand two[2];
        if (st->nops == 1) {
            two[0] = op_int(0);
            two[1] = o[0];
            CHECK(line, m, two, 2, K_INT | K_LABEL, K_REG);
            c16 = fit_extended(st, two[0].value, 16);
            return (5UL << 28) | (c16 << 12) | (unsigned long)two[1].reg;
        }
        CHECK(line, m, o, st->nops, K_INT | K_LABEL, K_REG);
        v = o[0].kind == OP_LABEL ? label_value(st, &o[0], 1, RELOC_SAVPC16) : o[0].value;
        c16 = fit_extended(st, v, 16);
        return (5UL << 28) | (c16 << 12) | (unsigned long)o[1].reg;
    }

    if (SAME(m, "push")) {
        CHECK(line, m, o, st->nops, K_REG);
        return (0xBUL << 28) | ((unsigned long)o[0].reg << 4);
    }

    if (SAME(m, "pop")) {
        CHECK(line, m, o, st->nops, K_REG);
        return (0xAUL << 28) | (unsigned long)o[0].reg;
    }

    if (SAME(m, "readintid")) {
        CHECK(line, m, o, st->nops, K_REG);
        return (0xCUL << 28) | (unsigned long)o[0].reg;
    }

    if (SAME(m, "halt")) {
        check_operands(line, m, o, st->nops, NULL, 0);
        return 0xFFFFFFFFUL;
    }
    if (SAME(m, "reti")) {
        check_operands(line, m, o, st->nops, NULL, 0);
        return 4UL << 28;
    }
    if (SAME(m, "ccache")) {
        check_operands(line, m, o, st->nops, NULL, 0);
        return 7UL << 28;
    }
    if (SAME(m, "ccached")) {
        check_operands(line, m, o, st->nops, NULL, 0);
        return (7UL << 28) | 1UL;
    }
    if (SAME(m, "nop")) {
        /* or r0 r0 r0, which is the all-zero word. */
        check_operands(line, m, o, st->nops, NULL, 0);
        return 0;
    }

    fail(line, "unknown instruction");
    return 0;
}

/* Pass 2 over every statement: the words of the image, in order. */
/* Lay the sections out in the image at base: text, rodata, data, bss, each in its order. */
static void layout(Object *o, long long base) {
    unsigned long addr = (unsigned long)base, i;
    int kind;
    for (kind = SEC_TEXT; kind <= SEC_BSS; kind++) {
        for (i = 0; i < o->nsections; i++) {
            if (o->sections[i].kind == kind) {
                o->sections[i].start = addr;
                addr += o->sections[i].size;
            }
        }
    }
}

/* Record the relocation of statement st, in its section. */
static void add_reloc(Object *o, const Stmt *st) {
    ObjReloc *r;
    if (o->nrelocs >= o->cap_relocs) {
        o->relocs = obj_room(o->relocs, o->nrelocs, &o->cap_relocs, sizeof *o->relocs);
    }
    r = &o->relocs[o->nrelocs++];
    r->section = (unsigned long)st->sec;
    r->offset = st->off;
    r->kind = rel_kind;
    r->symbol = (unsigned long)rel_sym->index;
    r->addend = rel_addend;
}

/* The symbol table of an object: every label, in index order. */
static void add_symbols(Object *o) {
    int i, n = sym_label_count();
    for (i = 0; i < n; i++) {
        Sym *s = sym_label(i);
        ObjSymbol *y;
        o->symbols = obj_room(o->symbols, o->nsymbols, &o->cap_symbols, sizeof *o->symbols);
        y = &o->symbols[o->nsymbols++];
        y->name = s->name;
        y->section = s->section == SYM_NO_SECTION ? OBJ_UNDEF : (unsigned long)s->section;
        y->value = (unsigned long)s->value;
        y->global = s->global;
    }
}

/* After pass 1: lay the sections out (for an object they start at 0 and the labels stay
   offsets; otherwise they go in the image at base) and give each its words, zeroed. */
void encode_begin(Unit *u, int object, long long base) {
    Object *o = &u->obj;
    unsigned long i;
    unit = u;
    as_object = object;
    if (!object) {
        layout(o, base);
    }
    for (i = 0; i < o->nsections; i++) {
        o->sections[i].words = calloc(o->sections[i].size / 4 + 1, sizeof *o->sections[i].words);
    }
}

/* Encode one statement of pass 2 into the words of its section (a .zero gives none). */
void emit_stmt(Unit *u, Stmt *st) {
    unsigned long w;
    if (st->mnem[0] == '.' && SAME(st->mnem, ".zero")) {
        return;
    }
    rel_kind = 0;
    rel_addend = 0;
    w = encode_stmt(st);
    u->obj.sections[st->sec].words[st->off / 4] = w & 0xFFFFFFFFUL;
    if (rel_kind) {
        add_reloc(&u->obj, st);
    }
}

/* After pass 2: the symbol table of an object. */
void encode_end(Unit *u, int object) {
    if (object) {
        add_symbols(&u->obj);
    }
}
