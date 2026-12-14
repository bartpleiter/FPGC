/* b32as, the passes over the source. Pass 1 (placing): each line becomes statements in the
   current section, pseudo-instructions are expanded, .ds strings become .dw words, .equ
   constants go into the table, each label gets its offset in its section, and the
   object directives (.global, the sections, .zero) change where the next
   ones go. Pass 2 reads the file again and encodes each statement as it comes (emit_stmt):
   the statements themselves are never kept, so the memory does not grow with the source.
   Pass 2 does the same walk; the directives that pass 1 did are skipped there. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "asm.h"

/* The section kinds by their directive, or -1 when the word is not one. */
static int section_kind(const char *word) {
    switch (word[1]) { /* the second byte picks the one name that can match */
    case 't':
        return SAME(word, ".text") ? SEC_TEXT : -1;
    case 'r':
        return SAME(word, ".rodata") ? SEC_RODATA : -1;
    case 'd':
        return SAME(word, ".data") ? SEC_DATA : -1;
    case 'b':
        return SAME(word, ".bss") ? SEC_BSS : -1;
    default:
        return -1;
    }
}

/* Start a new section of this kind and name; the statements after it go there. */
static void new_section(Unit *u, int kind, const char *name, int line) {
    ObjSection *s;
    unsigned long i;
    char msg[300];
    for (i = 0; i < u->obj.nsections; i++) {
        if (streq(u->obj.sections[i].name, name)) {
            snprintf(msg, sizeof msg, "section '%s' is defined twice", name);
            fail(line, msg);
        }
    }
    u->obj.sections = obj_room(u->obj.sections, u->obj.nsections, &u->obj.cap_sections,
                               sizeof *u->obj.sections);
    s = &u->obj.sections[u->obj.nsections];
    memset(s, 0, sizeof *s);
    s->name = perm_strndup(name, strlen(name));
    s->kind = kind;
    u->cur = (int)u->obj.nsections;
    u->obj.nsections++;
}

/* Pass 2: the section of this name (it was made in pass 1). */
static void find_section(Unit *u, const char *name, int line) {
    unsigned long i;
    for (i = 0; i < u->obj.nsections; i++) {
        if (streq(u->obj.sections[i].name, name)) {
            u->cur = (int)i;
            return;
        }
    }
    fail(line, "no such section");
}

/* Before the first directive, the statements are in a text section named "text" (the first
   section, made in pass 1). */
static void ensure_section(Unit *u, int line) {
    if (u->cur < 0) {
        if (u->pass == 1) {
            new_section(u, SEC_TEXT, "text", line);
        } else {
            u->cur = 0;
        }
    }
}

/* Append a statement to the current section: one word, or .zero's N words. Pass 1 only
   counts the words; pass 2 encodes the statement at its offset. */
static void add_stmt(Unit *u, const char *mnem, int nops, const Operand *ops, int line) {
    ObjSection *sec;
    unsigned long words = 1;
    int wanted = mnem[0] == '.' && SAME(mnem, ".zero");
    if (u->cur < 0) {
        ensure_section(u, line);
    }
    sec = &u->obj.sections[u->cur];
    if (wanted) {
        words = (unsigned long)ops[0].value;
    }
    if (sec->kind == SEC_BSS && !wanted) {
        fail(line, "a .bss section holds only .zero and labels");
    }
    if (u->pass == 1) {
        /* the sections' words are allocated from their sizes in pass 2: the total is bounded here */
        u->bytes += 4 * words;
        if (u->bytes > IMAGE_LIMIT) {
            fail(line, "the program is more than the 64 MiB of SDRAM");
        }
    }
    if (u->pass == 2) {
        Stmt st;
        st.mnem = mnem;
        st.nops = nops;
        st.ops = ops;
        st.line = line;
        st.sec = u->cur;
        st.off = sec->size;
        emit_stmt(u, &st);
    }
    sec->size += 4 * words;
}

/* A directive .global NAME ...: the names are global symbols, defined here or not. */
static void add_global(const char *rest, int line) {
    Tokens t = split_tokens((char *)rest);
    int i;
    char msg[300];
    if (t.count == 0) {
        fail(line, ".global needs at least one name");
    }
    for (i = 0; i < t.count; i++) {
        Sym *s;
        if (!is_name(t.items[i])) {
            fail(line, ".global needs names");
        }
        s = sym_find(t.items[i]);
        if (s && s->kind == SYM_CONST) {
            snprintf(msg, sizeof msg, "'%s' is a constant, not a label", t.items[i]);
            fail(line, msg);
        }
        if (!s) {
            s = sym_add(t.items[i], SYM_LABEL, 0);
        }
        s->global = 1;
    }
}

/* A .ds line: one string in double quotes, as data words (4 characters a word, the
   first in the lowest byte, a NUL after the text, zero-padded to a whole word). */
static void add_string(Unit *u, const char *rest, int line) {
    unsigned long n = strlen(rest), len, i;
    char *data;
    if (n < 2 || rest[0] != '"' || rest[n - 1] != '"') {
        fail(line, ".ds needs one string in double quotes");
    }
    data = perm_alloc(n + 4);
    len = unquote(rest + 1, n - 2, '"', data, line);
    data[len++] = 0;
    while (len % 4) {
        data[len++] = 0;
    }
    for (i = 0; i < len; i += 4) {
        unsigned long w = (unsigned long)(unsigned char)data[i] |
                          ((unsigned long)(unsigned char)data[i + 1] << 8) |
                          ((unsigned long)(unsigned char)data[i + 2] << 16) |
                          ((unsigned long)(unsigned char)data[i + 3] << 24);
        Operand o = op_int((long long)w);
        add_stmt(u, ".dw", 1, &o, line);
    }
}

/* An .equ line: a name and a number (or a constant). */
static void add_equ(const char *rest, int line) {
    Tokens t = split_tokens((char *)rest);
    Operand value;
    char msg[300];
    if (t.count != 2) {
        fail(line, ".equ needs a name and a value");
    }
    if (!is_name(t.items[0]) || reg_number(t.items[0]) >= 0) {
        fail(line, "this name can't be the name of a constant");
    }
    parse_operand(t.items[1], line, &value);
    if (value.kind != OP_INT) {
        fail(line, "the value of a constant must be a number or a constant");
    }
    if (sym_find(t.items[0])) {
        snprintf(msg, sizeof msg, "'%s' is defined twice", t.items[0]);
        fail(line, msg);
    }
    sym_add(t.items[0], SYM_CONST, value.value)->def_line = line;
}

/* An instruction line (or .dw): its operands are read, and the pseudo-instructions
   load32 and addr2reg are expanded here. */
static void add_instruction(Unit *u, const char *mnem, const char *rest, int line) {
    Operand ops[3], pair[2];
    char *p = (char *)rest, *tok;
    int count = 0;
    /* Pass 1 needs only the size of a plain instruction (one word): its operands are read in
       pass 2, which rejects the same files. */
    if (u->pass == 1 && !(mnem[0] == 'l' && SAME(mnem, "load32")) &&
        !(mnem[0] == 'a' && SAME(mnem, "addr2reg")) &&
        !(mnem[0] == '.' && (SAME(mnem, ".dw") || SAME(mnem, ".zero")))) {
        add_stmt(u, mnem, 0, NULL, line);
        return;
    }
    if (mnem[0] == '.' && SAME(mnem, ".dw")) {
        /* each value is one word; pass 1 does not read them (pass 2 does, and rejects the same) */
        NEXT_TOKEN(p, tok);
        for (count = 0; tok != NULL; count++) {
            Operand o;
            if (u->pass == 2) {
                parse_operand(tok, line, &o);
            }
            add_stmt(u, ".dw", 1, &o, line);
            NEXT_TOKEN(p, tok);
        }
        if (count == 0) {
            fail(line, ".dw needs at least one value");
        }
        return;
    }
    NEXT_TOKEN(p, tok);
    while (tok != NULL) {
        if (count == 3) {
            fail(line, "too many operands");
        }
        parse_operand(tok, line, &ops[count]);
        count++;
        NEXT_TOKEN(p, tok);
    }
    if (mnem[0] == 'l' && SAME(mnem, "load32")) {
        /* load low, and loadhi high only when the high half is not 0. */
        long long value;
        CHECK(line, mnem, ops, count, K_INT, K_REG);
        value = ops[0].value;
        if (value < -(1LL << 31) || value >= (1LL << 32)) {
            fail(line, "the value does not fit in 32 bits");
        }
        pair[0] = op_int(value & 0xFFFF);
        pair[1] = ops[1];
        add_stmt(u, "load", 2, pair, line);
        if (((value >> 16) & 0xFFFF) != 0) {
            pair[0] = op_int((value >> 16) & 0xFFFF);
            add_stmt(u, "loadhi", 2, pair, line);
        }
        return;
    }
    if (mnem[0] == 'a' && SAME(mnem, "addr2reg")) {
        /* The label's low half, then its high half, always both. */
        CHECK(line, mnem, ops, count, K_LABEL, K_REG);
        pair[0] = op_label(ops[0].name, PART_LOW);
        pair[0].addend = ops[0].addend;
        pair[1] = ops[1];
        add_stmt(u, "load", 2, pair, line);
        pair[0] = op_label(ops[0].name, PART_HIGH);
        pair[0].addend = ops[0].addend;
        add_stmt(u, "loadhi", 2, pair, line);
        return;
    }
    if (mnem[0] == '.' && SAME(mnem, ".zero")) {
        /* .zero N: N words of zero, N a number (or a constant) from 0 to 2^30. */
        CHECK(line, mnem, ops, count, K_INT);
        if (ops[0].value < 0 || ops[0].value > (1LL << 30)) {
            fail(line, "the count of .zero must be from 0 to 2^30");
        }
        add_stmt(u, mnem, 1, ops, line);
        return;
    }
    add_stmt(u, mnem, count, ops, line);
}

/* A label line: the name is new (or only declared .global), and the label is the offset of
   the next statement in the current section. Pass 1 only. */
static void add_label(Unit *u, const char *name, int line) {
    char msg[300];
    Sym *s = sym_find(name);
    if (s && (s->kind == SYM_CONST || s->section != SYM_NO_SECTION)) {
        snprintf(msg, sizeof msg, "'%s' is defined twice", name);
        fail(line, msg);
    }
    if (!s) {
        s = sym_add(name, SYM_LABEL, 0);
    }
    s->section = u->cur;
    s->value = (long long)u->obj.sections[u->cur].size;
}

/* Whether a line may be a statement of more than one word, or a directive: those start with
   a dot, or with load32 or addr2reg (the others are one word, and pass 1 need not read them).
   A macro: pass 1 tests it on every line. */

#define sized_by_operands(c) ((c)[0] == '.' || ((c)[0] == 'l' && (c)[1] == 'o' && (c)[2] == 'a' && \
    (c)[3] == 'd' && (c)[4] == '3') || ((c)[0] == 'a' && (c)[1] == 'd' && (c)[2] == 'd' && \
    (c)[3] == 'r' && (c)[4] == '2'))

/* One pass over every line of the file at path. */
void place(const char *path, Unit *u, int pass) {
    Source src;
    char *code;
    int line = 0;
    unsigned long i, n;
    u->pass = pass;
    u->cur = -1;
    if (pass == 2) {
        for (i = 0; i < u->obj.nsections; i++) {
            u->obj.sections[i].size = 0;
        }
    }
    if (!source_open(&src, path)) {
        fprintf(stderr, "b32as: cannot read %s\n", path);
        exit(1);
    }
    while ((code = read_line(&src, &n)) != NULL) {
        char *rest;
        line++;
        if (n == 0) {
            continue;
        }
        if (code[n - 1] == ':') {
            code[n - 1] = 0;
            if (is_name(code)) {
                ensure_section(u, line);
                if (pass == 1) {
                    add_label(u, code, line);
                }
                continue;
            }
            code[n - 1] = ':';
        }
        if (pass == 1 && !sized_by_operands(code)) { /* add_stmt for one word, inline */
            if (u->cur < 0) {
                ensure_section(u, line);
            }
            if (u->obj.sections[u->cur].kind == SEC_BSS) {
                fail(line, "a .bss section holds only .zero and labels");
            }
            u->obj.sections[u->cur].size += 4;
            continue;
        }
        rest = code;
        while (*rest && !is_space((unsigned char)*rest)) {
            rest++;
        }
        if (*rest) {
            *rest++ = 0;
            rest = trim(rest, (long)(n - (unsigned long)(rest - code)), &n);
        }
        if (code[0] != '.' || (code[1] == 'd' && code[2] == 'w' && code[3] == 0)) {
            add_instruction(u, code, rest, line);
        } else if (SAME(code, ".ds")) {
            add_string(u, rest, line);
        } else if (SAME(code, ".equ")) {
            if (pass == 1) {
                add_equ(rest, line);
            }
        } else if (SAME(code, ".global")) {
            if (pass == 1) {
                add_global(rest, line);
            }
        } else if (section_kind(code) >= 0) {
            Tokens t = split_tokens(rest);
            if (t.count != 1 || !is_name(t.items[0])) {
                fail(line, "a section directive needs one name");
            }
            if (pass == 1) {
                new_section(u, section_kind(code), t.items[0], line);
            } else {
                find_section(u, t.items[0], line);
            }
        } else {
            add_instruction(u, code, rest, line);
        }
    }
    source_close(&src);
}
