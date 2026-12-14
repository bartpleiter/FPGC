/* b32as, lines, comments, tokens and operands. Nothing here
   is placed or encoded. The rules are those of b32asm's assembler.py. */
#include <string.h>

#include "asm.h"

static int cls_ready;
static void init_classes(void);

/* Whether s is a name: a letter or _, then letters, digits or _. */
int is_name(const char *s) {
    if (!cls_ready) {
        init_classes();
    }
    if (!(byte_class[(unsigned char)*s] & 16)) {
        return 0;
    }
    for (s++; *s; s++) {
        if (!(byte_class[(unsigned char)*s] & 32)) {
            return 0;
        }
    }
    return 1;
}

/* The number of a register r0 to r15, or -1 when s is not one. */
int reg_number(const char *s) {
    if (s[0] != 'r') {
        return -1;
    }
    if (s[1] >= '0' && s[1] <= '9' && s[2] == 0) {
        return s[1] - '0';
    }
    if (s[1] == '1' && s[2] >= '0' && s[2] <= '5' && s[3] == 0) {
        return 10 + (s[2] - '0');
    }
    return -1;
}

/* Whether s is r followed by digits (such as r16 or r01): an error when it is used. */
int is_reg_like(const char *s) {
    int i;
    if (s[0] != 'r' || s[1] < '0' || s[1] > '9') {
        return 0;
    }
    for (i = 1; s[i]; i++) {
        if (s[i] < '0' || s[i] > '9') {
            return 0;
        }
    }
    return 1;
}

/* Numbers are saturated here: every range check fails above this, and no value is
   computed from them. */
#define NUM_LIMIT (1LL << 40)

/* The value of each byte as a digit (0 to 15 for 0-9, a-f, A-F), or 99 for any other byte:
   one lookup, so a digit is tested without a call. Filled by init_classes. */
static unsigned char dval[256];

/* Parse a number: an optional -, then 0x hex, 0b binary or decimal digits, with _
   allowed between digits. Returns 1 and the value, or 0 when s is not a number. */
int parse_number(const char *s, long long *out) {
    int neg = 0, base = 10;
    long long v = 0;
    unsigned long w = 0;
    if (!cls_ready) {  /* the --base option is parsed before any file is read */
        init_classes();
    }
    if (*s == '-') {
        neg = 1;
        s++;
    }
    if (s[0] == '0' && s[1] == 'x') {
        base = 16;
        s += 2;
    } else if (s[0] == '0' && s[1] == 'b') {
        base = 2;
        s += 2;
    }
    if (dval[(unsigned char)*s] >= base) {
        return 0;
    }
    /* The digits are read in 32 bits while the value is below 2^28 (so one more digit
       cannot overflow), then in 64 bits, saturated at NUM_LIMIT, as before. */
    for (;;) {
        int d = dval[(unsigned char)*s];
        if (d < base) {
            if (w >= 0x10000000UL) {
                break;
            }
            w = w * base + d;
            s++;
        } else if (*s == '_' && dval[(unsigned char)s[1]] < base) {
            s++;
        } else {
            break;
        }
    }
    v = (long long)w;
    for (;;) {
        int d = dval[(unsigned char)*s];
        if (d < base) {
            v = v * base + d;
            if (v > NUM_LIMIT) {
                v = NUM_LIMIT;
            }
            s++;
        } else if (*s == '_' && dval[(unsigned char)s[1]] < base) {
            s++;
        } else {
            break;
        }
    }
    if (*s) {
        return 0;
    }
    *out = neg ? -v : v;
    return 1;
}

/* The byte classes, one lookup per byte: 1 for a byte that can start a line break, 2 for
   the bytes that matter to a line's comment and quotes (; " ' backslash, and NUL), 4 for the
   bytes that matter to the tokens (spaces, ' and backslash), 8 for a space. */
unsigned char byte_class[256];
/* 1 for the bytes that stop a line's scan (cls & 3, NUL included): the buffer's byte after
   the text is 0, so the scan always stops within the buffer. */
static unsigned char stop[256];

/* The first j from j on whose byte is one of the bytes marked in t (0 in t is not one). The
   scan ends at a marked byte, so the table's marks must include NUL, which ends every text. */
static unsigned long skip_plain(const unsigned char *b, const unsigned char *t, unsigned long j) {
    while (!t[b[j]]) {
        j++;
    }
    return j;
}

static void init_classes(void) {
    int c;
    for (c = 0; c < 256; c++) {
        byte_class[c] = 0;
        dval[c] = 99;
        if (c >= '0' && c <= '9') {
            dval[c] = (unsigned char)(c - '0');
        } else if (c >= 'a' && c <= 'f') {
            dval[c] = (unsigned char)(c - 'a' + 10);
        } else if (c >= 'A' && c <= 'F') {
            dval[c] = (unsigned char)(c - 'A' + 10);
        }
        if (c <= 0x1e || c == 0xC2 || c == 0xE2) {
            byte_class[c] |= 1;
        }
        if (c == ';' || c == '"' || c == '\'' || c == '\\' || c == 0) {
            byte_class[c] |= 2;
        }
        stop[c] = (byte_class[c] & 3) != 0;
        if (c <= ' ' || c == '\'' || c == '\\') {
            byte_class[c] |= 4;
        }
        if (c == ' ' || (c >= '\t' && c <= '\r') || (c >= 0x1c && c <= 0x1f)) {
            byte_class[c] |= 8;
        }
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_') {
            byte_class[c] |= 16 | 32;
        } else if (c >= '0' && c <= '9') {
            byte_class[c] |= 32;
        }
    }
    cls_ready = 1;
}

/* Open the source file. Returns 0 when it cannot be read. */
int source_open(Source *s, const char *path) {
    if (!cls_ready) {
        init_classes();
    }
    s->f = fopen(path, "rb");
    s->pos = 0;
    s->len = 0;
    s->eof = 0;
    s->text = NULL;
    s->cap = 0;
    return s->f != NULL;
}

/* Close it. */
void source_close(Source *s) {
    fclose(s->f);
    s->f = NULL;
}

/* Make at least k bytes available from pos (fewer only at the end of the file). Returns
   whether k are. The bytes not yet used move to the front of the buffer first. */
static int fill(Source *s, unsigned long k) {
    while (s->len - s->pos < k && !s->eof) {
        unsigned long got;
        memmove(s->buf, s->buf + s->pos, s->len - s->pos);
        s->len -= s->pos;
        s->pos = 0;
        got = fread(s->buf + s->len, 1, sizeof s->buf - 1 - s->len, s->f);
        if (got == 0) {
            s->eof = 1;
        }
        s->len += got;
        s->buf[s->len] = 0;
    }
    return s->len - s->pos >= k;
}

/* Whether c, the first byte just read, starts a line break, which is read to its end: \n,
   \r, \r\n, \v, \f, \x1c to \x1e, and the UTF-8 forms of U+0085, U+2028 and U+2029, as
   Python's splitlines() takes them. Only the bytes that can start one are looked at. */
static int is_break(Source *s, int c) {
    switch (c) {
    case '\r':
        if (fill(s, 1) && s->buf[s->pos] == '\n') {
            s->pos++;
        }
        return 1;
    case '\n': case '\v': case '\f': case 0x1c: case 0x1d: case 0x1e:
        return 1;
    case 0xC2:
        if (fill(s, 1) && s->buf[s->pos] == 0x85) {
            s->pos++;
            return 1;
        }
        return 0;
    case 0xE2:
        if (fill(s, 2) && s->buf[s->pos] == 0x80 &&
            (s->buf[s->pos + 1] == 0xA8 || s->buf[s->pos + 1] == 0xA9)) {
            s->pos += 2;
            return 1;
        }
        return 0;
    default:
        return 0;
    }
}

/* The next line, without its break and its comment, with the spaces at both ends removed
   (in place, in the buffer of s). Returns NULL at the end, else the line, and its length in
   *len (the text ends with a NUL there). The text after the last break is a line only when
   it is not empty. A ; outside a string or a character starts a comment, which goes to the
   end of the line; a NUL byte ends the text, as it ends a C string. The bytes are copied in
   runs up to the next byte that needs a look: a break, a quote, a backslash, ; or NUL. */
char *read_line(Source *s, unsigned long *len) {
    unsigned long n = 0;
    char quote = 0;
    int escaped = 0, comment = 0;
    if (s->pos == s->len && !fill(s, 1)) {
        return NULL;
    }
    /* The common case, done in place: the line is in the buffer and ends at a \n (or at a
       ; comment that ends at one) with no quote or backslash before it. The line's bytes
       are not copied: the break is overwritten by the NUL that ends the text. */
    {
        const unsigned char *b = s->buf;
        const unsigned char *st = stop;
        unsigned long start = s->pos, j = start, k;
        j = skip_plain(b, st, j);
        if (b[j] == ';') {
            k = j;
            while (!(byte_class[b[k]] & 1)) {
                k++;
            }
            if (b[k] == '\n') {
                s->buf[j] = 0;
                s->pos = k + 1;
                return trim((char *)s->buf + start, (long)(j - start), len);
            }
        } else if (b[j] == '\n') {
            s->buf[j] = 0;
            s->pos = j + 1;
            return trim((char *)s->buf + start, (long)(j - start), len);
        }
    }
    for (;;) {
        const unsigned char *b = s->buf;
        unsigned long i = s->pos, lim = s->len;
        char *t;
        int c;
        if (n + (lim - i) + 2 > s->cap) {
            s->cap = 2 * (n + (lim - i) + 2);
            s->text = xrealloc(s->text, s->cap);
        }
        t = s->text + n;
        if (comment) {
            while (!(byte_class[b[i]] & 1)) {
                i++;
            }
        } else {
            if (!escaped) {
                while (!(byte_class[b[i]] & 3)) {
                    *t++ = (char)b[i];
                    i++;
                }
            }
        }
        n = (unsigned long)(t - s->text);
        if (i == lim) {
            s->pos = i;
            if (!fill(s, 1)) {
                break;
            }
            continue;
        }
        c = b[i];
        s->pos = i + 1;
        if ((byte_class[c] & 1) && is_break(s, c)) {
            break;
        }
        if (c == 0) {
            comment = 1;
        }
        if (comment) {
            continue;
        }
        if (escaped) {
            escaped = 0;
        } else if (byte_class[c] & 2) {
            if (c == '\\' && quote) {
                escaped = 1;
            } else if ((c == '"' || c == '\'') && (!quote || c == quote)) {
                quote = quote ? 0 : (char)c;
            } else if (c == ';' && !quote) {
                comment = 1;
                continue;
            }
        }
        s->text[n++] = (char)c;
    }
    s->text[n] = 0;
    return trim(s->text, (long)n, len);
}

/* Remove the spaces at both ends of the n characters of s (in place). Returns the new start,
   and its length in *len (the text ends with a NUL there). */
char *trim(char *s, long n, unsigned long *len) {
    unsigned long m = (unsigned long)n;
    while (m > 0 && (byte_class[(unsigned char)s[m - 1]] & 8)) {
        s[--m] = 0;
    }
    while (m > 0 && (byte_class[(unsigned char)*s] & 8)) {
        s++;
        m--;
    }
    *len = m;
    return s;
}

/* The tokens of an operand list, split at spaces and tabs. A space inside a character
   literal such as ' ' does not split. The tokens are NUL-terminated in text, which is
   changed in place. A token is scanned once: an escape or a quote only matters inside a
   character literal, and no literal is open at the start of a token. */

/* The tokens of an operand list, split at spaces and tabs. A space inside a character
   literal such as ' ' does not split. The tokens are NUL-terminated in text, which is
   changed in place. A token is scanned once: an escape or a quote only matters inside a
   character literal, and no literal is open at the start of a token. */
Tokens split_tokens(char *text) {
    /* The token list is kept here (one list: the tokens are used before the next line). */
    static char **items;
    static int cap;
    Tokens T;
    char *p = text, *tok;
    T.count = 0;
    T.cap = 0;
    T.items = NULL;
    NEXT_TOKEN(p, tok);
    while (tok != NULL) {
        if (T.count == cap) {
            int ncap = cap ? 2 * cap : 8;
            items = xrealloc(items, ncap * sizeof *items);
            cap = ncap;
        }
        items[T.count++] = tok;
        NEXT_TOKEN(p, tok);
    }
    T.items = items;
    T.cap = cap;
    return T;
}

/* The characters between the quotes of a string or a character, with the escapes
   replaced, written to out. Returns how many. Only ASCII is allowed. */
unsigned long unquote(const char *t, unsigned long len, char quote, char *out, int line) {
    unsigned long i = 0, n = 0;
    while (i < len) {
        unsigned char c = (unsigned char)t[i];
        char r = 0;
        if (c == '\\') {
            char e;
            i++;
            if (i >= len) {
                fail(line, "unknown escape at the end of the text");
            }
            e = t[i];
            switch (e) {
            case 'r': r = '\r'; break;
            case 'n': r = '\n'; break;
            case 't': r = '\t'; break;
            case '0': r = 0; break;
            case '\\': r = '\\'; break;
            case '"': r = '"'; break;
            case '\'': r = '\''; break;
            default: fail(line, "unknown escape");
            }
        } else if (c == (unsigned char)quote) {
            fail(line, "a quote inside quotes needs a backslash");
            r = 0;
        } else {
            r = (char)c;
        }
        if (c >= 0x80) {
            fail(line, "only ASCII characters are allowed");
        }
        out[n++] = r;
        i++;
    }
    return n;
}

/* An operand that is a register. */
Operand op_reg(int reg) {
    Operand o;
    o.kind = OP_REG;
    o.reg = reg;
    o.value = 0;
    o.name = NULL;
    o.part = PART_ADDR;
    o.addend = 0;
    o.sym = NULL;
    return o;
}

/* An operand that is a number. */
Operand op_int(long long value) {
    Operand o;
    o.kind = OP_INT;
    o.reg = 0;
    o.value = value;
    o.name = NULL;
    o.part = PART_ADDR;
    o.addend = 0;
    o.sym = NULL;
    return o;
}

/* An operand that is a label, or one half of it. */
Operand op_label(const char *name, int part) {
    Operand o;
    o.kind = OP_LABEL;
    o.reg = 0;
    o.value = 0;
    o.name = name;
    o.part = part;
    o.addend = 0;
    o.sym = NULL;
    return o;
}

/* A label with an addend, NAME+N or NAME-N (N a number, in bytes), set in o. The name is
   copied; the number is read as the sign and the digits after it. */
static void label_addend(const char *tok, int line, Operand *o) {
    const char *sign = strpbrk(tok + 1, "+-");
    char *name;
    const char *num;
    long long v;
    if (!sign) {
        fail(line, "invalid operand");
    }
    name = perm_strndup(tok, sign - tok);
    if (!is_name(name) || is_reg_like(name) || (sym_find(name) && sym_find(name)->kind == SYM_CONST)) {
        fail(line, "invalid operand");
    }
    num = sign + (*sign == '+');
    if (!parse_number(num, &v)) {
        fail(line, "invalid operand");
    }
    o->kind = OP_LABEL;
    o->name = name;
    o->value = 0;
    o->addend = v;
    o->sym = NULL;
    o->part = PART_ADDR;
}

/* One operand token, set in *o: a register, a constant, a label, a character or a number.
   (Filled in place: an operand is copied only when it is kept.) */
void parse_operand(const char *tok, int line, Operand *o) {
    long long v;
    Sym *s;
    unsigned long len;
    char chars[2];
    o->kind = OP_INT;
    o->reg = 0;
    o->value = 0;
    /* Only a name (it starts with a letter or _) can be a register, a constant or a label. */
    if (byte_class[(unsigned char)tok[0]] & 16) {
        if (tok[0] == 'r') {
            int r = reg_number(tok);
            if (r >= 0) {
                o->kind = OP_REG;
                o->reg = r;
                return;
            }
            if (is_reg_like(tok)) {
                fail(line, "there is no such register");
            }
        }
        if (is_name(tok)) {
            s = sym_find(tok);
            /* A constant defined on a later line was a label when this line was placed. */
            if (s && s->kind == SYM_CONST && s->def_line < line) {
                o->value = s->value;
                return;
            }
            o->kind = OP_LABEL;
            o->name = tok;
            o->sym = s;
            o->part = PART_ADDR;
            o->addend = 0;
            return;
        }
    }
    /* A number (it starts with a digit, or a minus sign) has no addend: parse_number refuses a sign after its first digit. */
    if (tok[0] != '\'' && tok[0] != '-' && !(tok[0] >= '0' && tok[0] <= '9') && strpbrk(tok + 1, "+-")) {
        label_addend(tok, line, o);
        return;
    }
    if (tok[0] == '\'') {
        len = strlen(tok);
        if (len < 2 || tok[len - 1] != '\'') {
            fail(line, "invalid character literal");
        }
        /* One character is at most two bytes of text (an escape), and chars holds two: a longer
           literal is an error, decided before it is decoded into chars. */
        if (len - 2 > sizeof chars || unquote(tok + 1, len - 2, '\'', chars, line) != 1) {
            fail(line, "a character literal must be one character");
        }
        o->value = (unsigned char)chars[0];
        return;
    }
    if (parse_number(tok, &v)) {
        o->value = v;
        return;
    }
    fail(line, "invalid operand");
}
