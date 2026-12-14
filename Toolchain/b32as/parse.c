/* b32as, pass 1: each line of the source becomes statements in the current section. The
   pseudo-instructions are expanded, .ds strings become .dw words, the labels get their
   offsets, and the constants (.equ) are replaced by their values. The lines are cut in
   place, so names point into the source text. */
#include <limits.h>

#include "asm.h"

/* Spaces and tabs separate the parts of a line. A \r does too, so that a file with \r\n
   line ends reads the same. */
static int is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r';
}

static int is_letter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static int is_digit(char c) {
    return c >= '0' && c <= '9';
}

/* Whether s is a name: a letter or _, then letters, digits or _. */
static int is_name(const char *s) {
    if (!is_letter(*s)) {
        return 0;
    }
    for (s++; *s; s++) {
        if (!is_letter(*s) && !is_digit(*s)) {
            return 0;
        }
    }
    return 1;
}

/* The number of the register r0 to r15, or -1. */
static int register_number(const char *s) {
    if (s[0] == 'r' && is_digit(s[1]) && s[2] == 0) {
        return s[1] - '0';
    }
    if (s[0] == 'r' && s[1] == '1' && s[2] >= '0' && s[2] <= '5' && s[3] == 0) {
        return 10 + s[2] - '0';
    }
    return -1;
}

/* Whether s is r and digits, like r16, which can't be a name. */
static int looks_like_register(const char *s) {
    if (s[0] != 'r' || !s[1]) {
        return 0;
    }
    for (s++; *s; s++) {
        if (!is_digit(*s)) {
            return 0;
        }
    }
    return 1;
}

/* The value of a digit, or 99 for any other character, which is too big for every base. */
static int digit_value(char c) {
    if (is_digit(c)) {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return 99;
}

/* A number: decimal, hex after 0x or binary after 0b, with a - in front for a negative one,
   and _ allowed between digits. Returns 0 when s isn't one, or doesn't fit in 64 bits. */
int parse_number(const char *s, long long *value) {
    int negative = *s == '-', base = 10;
    const char *digits;
    long long v = 0;
    if (negative) {
        s++;
    }
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'b')) {
        base = s[1] == 'x' ? 16 : 2;
        s += 2;
    }
    if (!*s) {
        return 0;
    }
    for (digits = s; *s; s++) {
        if (*s == '_' && s > digits && digit_value(s[-1]) < base && digit_value(s[1]) < base) {
            continue;
        }
        if (digit_value(*s) >= base || v > (LLONG_MAX - digit_value(*s)) / base) {
            return 0;
        }
        v = v * base + digit_value(*s);
    }
    *value = negative ? -v : v;
    return 1;
}

/* Cut the comment off a line. A ; inside a string or a character doesn't start one. */
static void strip_comment(char *s) {
    char quote = 0;
    int escaped = 0;
    for (; *s; s++) {
        if (escaped) {
            escaped = 0;
        } else if (*s == '\\' && quote) {
            escaped = 1;
        } else if ((*s == '"' || *s == '\'') && (!quote || *s == quote)) {
            quote = quote ? 0 : *s;
        } else if (*s == ';' && !quote) {
            *s = 0;
            return;
        }
    }
}

/* s without the spaces at both ends. */
static char *trim(char *s) {
    char *end = s + strlen(s);
    while (end > s && is_space(end[-1])) {
        end--;
    }
    *end = 0;
    while (is_space(*s)) {
        s++;
    }
    return s;
}

/* The next operand of a line, from *p on, or NULL after the last one. Operands are
   separated by spaces, but a space inside a character such as ' ' doesn't separate. */
static char *next_token(char **p) {
    char *s = *p, *token;
    int in_char = 0, escaped = 0;
    while (is_space(*s)) {
        s++;
    }
    if (!*s) {
        return NULL;
    }
    for (token = s; *s && (in_char || !is_space(*s)); s++) {
        if (escaped) {
            escaped = 0;
        } else if (*s == '\\' && in_char) {
            escaped = 1;
        } else if (*s == '\'') {
            in_char = !in_char;
        }
    }
    if (*s) {
        *s++ = 0;
    }
    *p = s;
    return token;
}

/* The character that an escape stands for: \r, \n, \t, \0, \\, \" or \'. */
static char escaped_char(char c, int line) {
    switch (c) {
    case 'r':
        return '\r';
    case 'n':
        return '\n';
    case 't':
        return '\t';
    case '0':
        return 0;
    case '\\':
    case '"':
    case '\'':
        return c;
    default:
        fail(line, "unknown escape '\\%c'", c);
        return 0;
    }
}

/* Replace the escapes in the len characters between the quotes of a string or a
   character, in place. Returns how many characters are left. */
static unsigned long unquote(char *s, unsigned long len, char quote, int line) {
    unsigned long i, n = 0;
    for (i = 0; i < len; i++) {
        char c = s[i];
        if (c == '\\') {
            if (i + 1 == len) {
                fail(line, "unknown escape '\\'");
            }
            c = escaped_char(s[++i], line);
        } else if (c == quote) {
            fail(line, "a %c inside quotes needs a \\", quote);
        } else if (c & 0x80) {
            fail(line, "only ASCII characters are allowed");
        }
        s[n++] = c;
    }
    return n;
}

static Operand number_operand(long long value) {
    Operand o = {0};
    o.kind = NUM;
    o.value = value;
    return o;
}

/* A label with an addend, NAME+N or NAME-N, or 0 when the token isn't one. */
static int label_with_addend(const char *token, Operand *o) {
    const char *sign = strpbrk(token + 1, "+-");
    char *name;
    Symbol *s;
    if (!sign) {
        return 0;
    }
    name = xmalloc(sign - token + 1);
    memcpy(name, token, sign - token);
    name[sign - token] = 0;
    s = find_symbol(name);
    if (!is_name(name) || looks_like_register(name) || (s && s->is_constant) ||
        !parse_number(sign + (*sign == '+'), &o->addend)) {
        return 0;
    }
    o->kind = LABEL;
    o->name = name;
    return 1;
}

/* One operand: a register, a constant, a label, a character or a number. A name is a
   constant only after its .equ, and a label otherwise. */
static Operand parse_operand(char *token, int line) {
    Operand o = {0};
    Symbol *s;
    unsigned long len = strlen(token);

    if (register_number(token) >= 0) {
        o.kind = REG;
        o.reg = register_number(token);
        return o;
    }
    if (looks_like_register(token)) {
        fail(line, "there is no register '%s'", token);
    }
    if (is_name(token)) {
        s = find_symbol(token);
        if (s && s->is_constant) {
            return number_operand(s->value);
        }
        o.kind = LABEL;
        o.name = token;
        return o;
    }
    if (token[0] == '\'') {
        if (len < 2 || token[len - 1] != '\'') {
            fail(line, "invalid character %s", token);
        }
        if (unquote(token + 1, len - 2, '\'', line) != 1) {
            fail(line, "a character literal must be one character");
        }
        return number_operand((unsigned char)token[1]);
    }
    if (parse_number(token, &o.value)) {
        o.kind = NUM;
        return o;
    }
    if (!label_with_addend(token, &o)) {
        fail(line, "invalid operand '%s'", token);
    }
    return o;
}

static int section_kind(const char *directive) {
    if (streq(directive, ".text")) {
        return SEC_TEXT;
    }
    if (streq(directive, ".rodata")) {
        return SEC_RODATA;
    }
    if (streq(directive, ".data")) {
        return SEC_DATA;
    }
    if (streq(directive, ".bss")) {
        return SEC_BSS;
    }
    return -1;
}

/* Start a section; the statements and labels after it go there. */
static void new_section(Program *p, int kind, const char *name, int line) {
    Object *o = &p->obj;
    unsigned long i;
    for (i = 0; i < o->nsections; i++) {
        if (streq(o->sections[i].name, name)) {
            fail(line, "section '%s' is defined twice", name);
        }
    }
    o->sections = obj_room(o->sections, o->nsections, &o->cap_sections, sizeof *o->sections);
    memset(&o->sections[o->nsections], 0, sizeof *o->sections);
    o->sections[o->nsections].name = name;
    o->sections[o->nsections].kind = kind;
    p->section = (int)o->nsections++;
}

/* The section that statements and labels go to. Before the first section directive,
   that is a text section named text. */
static ObjSection *current_section(Program *p, int line) {
    if (p->section < 0) {
        new_section(p, SEC_TEXT, "text", line);
    }
    return &p->obj.sections[p->section];
}

/* Add a statement at the end of the current section. */
static void add_statement(Program *p, Statement st) {
    ObjSection *section = current_section(p, st.line);
    int zero = streq(st.mnemonic, ".zero");
    unsigned long bytes = zero ? 4 * (unsigned long)st.ops[0].value : 4;
    if (section->kind == SEC_BSS && !zero) {
        fail(st.line, "a .bss section holds only .zero and labels");
    }
    p->bytes += bytes;
    if (p->bytes > IMAGE_LIMIT) {
        fail(st.line, "the program is more than the 64 MiB of SDRAM");
    }
    st.section = p->section;
    st.offset = section->size;
    section->size += bytes;
    if (p->count == p->cap) {
        p->cap = p->cap ? 2 * p->cap : 1024;
        p->statements = xrealloc(p->statements, p->cap * sizeof *p->statements);
    }
    p->statements[p->count++] = st;
}

/* A statement of one or two operands, for the pseudo-instructions and the data. */
static Statement statement(const char *mnemonic, Operand a, Operand b, int nops, int line) {
    Statement st = {0};
    st.mnemonic = mnemonic;
    st.ops[0] = a;
    st.ops[1] = b;
    st.nops = nops;
    st.line = line;
    return st;
}

/* A label: the offset of the next statement in the current section. The name may have
   been declared .global already. */
static void define_label(Program *p, const char *name, int line) {
    Symbol *s = find_symbol(name);
    ObjSection *section = current_section(p, line);
    if (s && (s->is_constant || s->section >= 0)) {
        fail(line, "'%s' is defined twice", name);
    }
    if (!s) {
        s = add_symbol(name, 0);
    }
    s->section = p->section;
    s->value = (long long)section->size;
}

/* .equ NAME VALUE, where the value is a number, a character or a constant. */
static void define_constant(char *rest, int line) {
    char *name = next_token(&rest), *token = next_token(&rest);
    Operand value;
    if (!token || next_token(&rest)) {
        fail(line, ".equ needs a name and a value");
    }
    if (!is_name(name) || register_number(name) >= 0) {
        fail(line, "'%s' can't be the name of a constant", name);
    }
    value = parse_operand(token, line);
    if (value.kind != NUM) {
        fail(line, "the value of %s must be a number or a constant", name);
    }
    if (find_symbol(name)) {
        fail(line, "'%s' is defined twice", name);
    }
    add_symbol(name, 1)->value = value.value;
}

/* .global NAME...: the labels that other objects can use. They may be defined here, or in
   another object. */
static void declare_globals(char *rest, int line) {
    char *name;
    int count = 0;
    while ((name = next_token(&rest)) != NULL) {
        Symbol *s = find_symbol(name);
        if (!is_name(name)) {
            fail(line, ".global needs names");
        }
        if (s && s->is_constant) {
            fail(line, "'%s' is a constant, not a label", name);
        }
        if (!s) {
            s = add_symbol(name, 0);
        }
        s->global = 1;
        count++;
    }
    if (count == 0) {
        fail(line, ".global needs at least one name");
    }
}

/* .ds "TEXT": the characters as data words, 4 to a word with the first in the lowest byte,
   then a 0, and zeros up to a whole word. */
static void add_string(Program *p, char *rest, int line) {
    unsigned long len = strlen(rest), n, i;
    if (len < 2 || rest[0] != '"' || rest[len - 1] != '"') {
        fail(line, ".ds needs one string in double quotes");
    }
    n = unquote(rest + 1, len - 2, '"', line);
    for (i = 0; i <= n; i += 4) {
        unsigned long word = 0, k;
        for (k = 0; k < 4 && i + k < n; k++) {
            word |= (unsigned long)(unsigned char)rest[1 + i + k] << (8 * k);
        }
        add_statement(p, statement(".dw", number_operand((long long)word), number_operand(0),
                                   1, line));
    }
}

/* An instruction or .dw, with load32 and addr2reg expanded into load and loadhi. */
static void add_instruction(Program *p, const char *mnemonic, char *rest, int line) {
    Statement st = statement(mnemonic, number_operand(0), number_operand(0), 0, line);
    char *token;

    if (streq(mnemonic, ".dw")) {
        while ((token = next_token(&rest)) != NULL) {
            st.ops[0] = parse_operand(token, line);
            st.nops = 1;
            add_statement(p, st);
        }
        if (st.nops == 0) {
            fail(line, ".dw needs at least one value");
        }
        return;
    }
    while ((token = next_token(&rest)) != NULL) {
        if (st.nops == 3) {
            fail(line, "too many operands");
        }
        st.ops[st.nops++] = parse_operand(token, line);
    }

    if (streq(mnemonic, "load32")) {
        /* load clears the high half, so loadhi is only needed when that isn't 0. */
        long long value;
        check(&st, 2, NUM, REG);
        value = st.ops[0].value;
        if (value < -(1LL << 31) || value >= (1LL << 32)) {
            fail(line, "%lld does not fit in 32 bits", value);
        }
        add_statement(p, statement("load", number_operand(value & 0xFFFF), st.ops[1], 2, line));
        if ((value >> 16) & 0xFFFF) {
            add_statement(p, statement("loadhi", number_operand((value >> 16) & 0xFFFF),
                                       st.ops[1], 2, line));
        }
    } else if (streq(mnemonic, "addr2reg")) {
        Operand half = st.ops[0];
        check(&st, 2, LABEL, REG);
        half.part = LOW_HALF;
        add_statement(p, statement("load", half, st.ops[1], 2, line));
        half.part = HIGH_HALF;
        add_statement(p, statement("loadhi", half, st.ops[1], 2, line));
    } else if (streq(mnemonic, ".zero")) {
        check(&st, 1, NUM);
        if (st.ops[0].value < 0 || st.ops[0].value > (1LL << 30)) {
            fail(line, "the count of .zero must be from 0 to 2^30");
        }
        add_statement(p, st);
    } else {
        add_statement(p, st);
    }
}

/* One line, without its comment and spaces: a label, a directive or an instruction. */
static void parse_line(Program *p, char *code, int line) {
    unsigned long len = strlen(code);
    char *rest = code;
    int kind;

    if (code[len - 1] == ':') {
        code[len - 1] = 0;
        if (is_name(code)) {
            define_label(p, code, line);
            return;
        }
        code[len - 1] = ':';
    }
    while (*rest && !is_space(*rest)) {
        rest++;
    }
    if (*rest) {
        *rest++ = 0;
    }
    rest = trim(rest);

    if (streq(code, ".ds")) {
        add_string(p, rest, line);
    } else if (streq(code, ".equ")) {
        define_constant(rest, line);
    } else if (streq(code, ".global")) {
        declare_globals(rest, line);
    } else if ((kind = section_kind(code)) >= 0) {
        char *name = next_token(&rest);
        if (!name || !is_name(name) || next_token(&rest)) {
            fail(line, "a section directive needs one name");
        }
        new_section(p, kind, name, line);
    } else {
        add_instruction(p, code, rest, line);
    }
}

void parse(char *text, Program *p) {
    char *next = text;
    int line = 0;
    p->section = -1;
    while (*next) {
        char *code = next;
        next = strchr(code, '\n');
        if (next) {
            *next++ = 0;
        } else {
            next = code + strlen(code);
        }
        line++;
        strip_comment(code);
        code = trim(code);
        if (*code) {
            parse_line(p, code, line);
        }
    }
}
