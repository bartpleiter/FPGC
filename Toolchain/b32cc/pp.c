/* pp.c: the preprocessor of b32cc.
 * the directives and the object-like macros; between the lexer and the parser. */
#define _DEFAULT_SOURCE /* for readlink */
#include "b32cc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* A macro: the name and the body, a copy of the #define line's tokens, and for a
 * function-like macro its parameters. */
struct Macro {
    struct Macro *next;
    struct Macro *hnext; /* the name-hash chain */
    char *name;
    int function; /* 1 when the ( followed the name without whitespace */
    int variadic; /* the last parameter is ... */
    int nparams; /* the parameters' number */
    char **params; /* the parameters' names (the ... excepted) */
    Token *body;
    Token *body_last;
};
typedef struct Macro Macro;

static Macro *macros;
static void pp_digraphs(Token *head); /* defined with the pasting code */

/* the macro list was scanned per identifier token (552M steps of the
 * self-compile model); a name hash makes the lookup O(1). The list stays for
 * pp_reset's walk and for the rehash. */
static Macro **mtab;
static int mtsz, mtn;

static unsigned macro_hash(const char *s, int n) {
    unsigned h = 2166136261U;
    for (int i = 0; i < n; i++)
        h = (h ^ (unsigned char)s[i]) * 16777619U;
    return h;
}

static Macro *macro_get_n(const char *s, int n) {
    if (!mtn)
        return NULL;
    unsigned i = macro_hash(s, n) & (unsigned)(mtsz - 1);
    for (Macro *m = mtab[i]; m; m = m->hnext) { /* strlen+strncmp as calls
         * cost more than the scan, and this runs for every identifier */
        const char *p = m->name;
        int j = 0;
        while (j < n && p[j] == s[j])
            j++;
        if (j == n && p[j] == '\0')
            return m;
    }
    return NULL;
}

static void macro_unhash(Macro *m) {
    Macro **p = &mtab[macro_hash(m->name, (int)strlen(m->name)) & (unsigned)(mtsz - 1)];
    for (; *p; p = &(*p)->hnext)
        if (*p == m) {
            *p = m->hnext;
            mtn--;
            return;
        }
}

static void macro_rehash(void) {
    int nsz = mtsz ? mtsz * 2 : 64;
    Macro **nt = xcalloc((size_t)nsz, sizeof *nt);
    for (Macro *m = macros; m; m = m->next) {
        unsigned i = macro_hash(m->name, (int)strlen(m->name)) & (unsigned)(nsz - 1);
        m->hnext = nt[i];
        nt[i] = m;
    }
    free(mtab);
    mtab = nt, mtsz = nsz;
}

static void macro_remove(const char *name) {
    Macro *t = macro_get_n(name, (int)strlen(name)); /* hash first; names unique, list scan is pointer loads */
    if (!t)
        return;
    Macro **p = &macros;
    while (*p && *p != t)
        p = &(*p)->next;
    if (*p) {
        *p = t->next;
        macro_unhash(t);
    }
}

static void macro_add(Macro *m) {
    macro_remove(m->name);
    m->next = macros;
    macros = m;
    if (mtn * 4 >= mtsz * 3)
        macro_rehash(); /* rebuilds every chain; m is in the list already */
    else {
        unsigned i = macro_hash(m->name, (int)strlen(m->name)) & (unsigned)(mtsz - 1);
        m->hnext = mtab[i];
        mtab[i] = m;
    }
    mtn++;
}

/* A hide set (C99 6.10.3): the macro names that must not expand the token.
 * The names are copies; the sets are never changed after being built. */
static HideSet *hs_add(HideSet *hs, const char *name) {
    HideSet *h = xcalloc(1, sizeof *h);
    h->name = xstrndup(name, strlen(name));
    h->next = hs;
    return h;
}

static int hs_has_n(const HideSet *hs, const char *s, int n) {
    for (; hs; hs = hs->next)
        if ((int)strlen(hs->name) == n && !strncmp(hs->name, s, (size_t)n))
            return 1;
    return 0;
}

/* A copy of the token's spelling. */
static char *tok_spelling(const Token *t) {
    return xstrndup(t->loc, (size_t)t->len);
}

/* A fresh copy of the token (next and hideset cleared; the spelling is shared). */
static Token *tok_copy(const Token *t) {
    Token *c = tok_alloc(); /* was xcalloc per copy */
    *c = *t;
    c->next = NULL;
    c->hideset = NULL;
    return c;
}

/* A token's spelling is name (a preprocessing identifier may be a keyword). The name is
 * compared by hand: no strlen and no strncmp call, one per token is a lot of steps. */
static int tok_name(const Token *t, const char *name) {
    if (t->kind != TK_IDENT && t->kind != TK_KEYWORD)
        return 0;
    const char *a = t->loc;
    int n = 0;
    for (; n < t->len; n++)
        if (a[n] != name[n])
            return 0;
    return name[n] == '\0';
}

/* the names of the parameters so far, one more (a copy of s). */
static char **param_push(char **params, int *pn, int *pcap, const char *s, int n) {
    if (*pn == *pcap) {
        *pcap = *pcap ? *pcap * 2 : 4;
        char **np = xmalloc((size_t)*pcap * sizeof *np);
        if (*pn)
            memcpy(np, params, (size_t)*pn * sizeof *np);
        params = np;
    }
    params[(*pn)++] = xstrndup(s, (size_t)n);
    return params;
}

/* the parameters of a function-like #define. open is the ( right after the name and
 * end the first at_bol token (or the eof) after the line; the names and ... go to the
 * pointers given. Returns the matching ). */
static Token *pp_define_params(Token *open, Token *end, char ***pparams, int *pn, int *pvar) {
    char **params = NULL;
    int n = 0, cap = 0, var = 0;
    Token *tok = open->next;
    for (;;) {
        if (tok == end)
            error_at(tok, "expected ',' or ')' in macro parameters");
        if (tok->kind == TK_PUNCT) {
            if (tok->len == 1 && tok->loc[0] == ')')
                break;
            if (tok->len == 1 && tok->loc[0] == ',') {
                tok = tok->next;
                continue;
            }
            if (tok->len == 3 && !strncmp(tok->loc, "...", 3)) {
                if (var)
                    error_at(tok, "expected ',' or ')' in macro parameters");
                var = 1;
                tok = tok->next;
                continue;
            }
            error_at(tok, "expected ',' or ')' in macro parameters");
        }
        if (var)
            error_at(tok, "expected ',' or ')' in macro parameters");
        if (tok->kind != TK_IDENT && tok->kind != TK_KEYWORD)
            error_at(tok, "expected ',' or ')' in macro parameters");
        if (tok_name(tok, "__VA_ARGS__") && !(tok->next->kind == TK_PUNCT && tok->next->len == 3
                                               && !strncmp(tok->next->loc, "...", 3)))
            error_at(tok, "__VA_ARGS__ can only appear in the expansion of a C99 variadic macro");
        for (int i = 0; i < n; i++)
            if ((int)strlen(params[i]) == tok->len && !strncmp(params[i], tok->loc, (size_t)tok->len))
                error_at(tok, "duplicate macro parameter '%.*s'", tok->len, tok->loc);
        params = param_push(params, &n, &cap, tok->loc, tok->len);
        tok = tok->next;
        if (!(tok->kind == TK_PUNCT && tok->len == 1 && (tok->loc[0] == ',' || tok->loc[0] == ')')))
            error_at(tok, "expected ',' or ')' in macro parameters");
    }
    *pparams = params;
    *pn = n;
    *pvar = var;
    return tok;
}

/* the index of the parameter the token names (the variadic one included through
 * __VA_ARGS__), or -1 when it names none. */
static int param_index(const Macro *m, const Token *t) {
    if (t->kind != TK_IDENT && t->kind != TK_KEYWORD)
        return -1;
    for (int i = 0; i < m->nparams; i++)
        if ((int)strlen(m->params[i]) == t->len && !strncmp(m->params[i], t->loc, (size_t)t->len))
            return i;
    if (m->variadic && tok_name(t, "__VA_ARGS__"))
        return m->nparams;
    return -1;
}

/* two function-like parameter lists are the same: the same names, in the same order
 * (the ... included). */
static int params_eq(const Macro *a, const Macro *b) {
    if (a->nparams != b->nparams || a->variadic != b->variadic)
        return 0;
    for (int i = 0; i < a->nparams; i++)
        if (strcmp(a->params[i], b->params[i]))
            return 0;
    return 1;
}

/* A conditional group: #if, #ifdef or #ifndef, with its #elif and #else. */
struct Cond {
    struct Cond *parent;
    int active; /* this group's lines come out */
    int taken; /* an active group of it has been seen (then #else is an error) */
    int any_taken; /* any group of it is active (then a later #elif is not evaluated) */
    Token *start; /* the directive that opened it (for the position of unterminated #if) */
};

static int cond_active(struct Cond *c) {
    return !c || c->active;
}

/* The tokens between the start of the line and end (exclusive) are the line's. */

/* Two bodies are the same macro body: the same tokens by spelling, with the same has_space
 * (the first one's excepted). b runs to end (exclusive). */
static int body_eq(Token *a, Token *b, Token *end) {
    int first = 1;
    for (; b != end; a = a->next, b = b->next) {
        if (!a || a->len != b->len || strncmp(a->loc, b->loc, (size_t)a->len))
            return 0;
        if (!first && a->has_space != b->has_space)
            return 0;
        first = 0;
    }
    return !a;
}

static Token *last_before(Token *tok, Token *end) {
    while (tok->next != end)
        tok = tok->next;
    return tok;
}

/* #define NAME body.
 * hash is the # and end the first at_bol token (or the eof) after the line. */
static Token *pp_define(Token *hash, Token *tok, Token *end) {
    if (tok == end)
        error_at(hash, "no macro name given in #define directive");
    if (tok->kind != TK_IDENT && tok->kind != TK_KEYWORD)
        error_at(tok, "macro names must be identifiers");
    if (tok_name(tok, "defined"))
        error_at(tok, "'defined' cannot be used as a macro name");
    if (tok_name(tok, "__VA_ARGS__"))
        error_at(tok, "__VA_ARGS__ can only appear in the expansion of a C99 variadic macro");
    Macro *m = xcalloc(1, sizeof *m);
    m->name = tok_spelling(tok);
    Token *body_start = tok->next;
    /* a ( right after the name, without whitespace, is function-like */
    if (tok->next != end && tok->next->kind == TK_PUNCT && tok->next->len == 1
        && tok->next->loc[0] == '(' && !tok->next->has_space) {
        m->function = 1;
        body_start = pp_define_params(tok->next, end, &m->params, &m->nparams, &m->variadic)->next;
    }
    /* A redefinition must be the same macro */
    Macro *old = macro_get_n(tok->loc, tok->len);
    if (old && (old->function != m->function || old->variadic != m->variadic
                || (m->function && !params_eq(old, m))
                || !body_eq(old->body, body_start, end)))
        error_at(tok, "'%.*s' redefined", tok->len, tok->loc);
    /* Whitespace between the name and a non-empty body (object-like only) */
    if (!m->function && tok->next != end && !tok->next->has_space)
        error_at(tok->next, "ISO C99 requires whitespace after the macro name");
    /* ## can't be first or last in a body */
    if (body_start != end) {
        if (!strncmp(body_start->loc, "##", 2))
            error_at(body_start, "'##' cannot appear at either end of a macro expansion");
        if (!strncmp(last_before(body_start, end)->loc, "##", 2))
            error_at(last_before(body_start, end), "'##' cannot appear at either end of a macro expansion");
    }
    /* the rest of a function-like body's checks */
    if (m->function) {
        for (Token *t = body_start; t != end; t = t->next) {
            if (t->kind == TK_PUNCT && t->len == 1 && t->loc[0] == '#') {
                if (t->next == end || param_index(m, t->next) < 0)
                    error_at(t, "'#' is not followed by a macro parameter");
            }
            if (tok_name(t, "__VA_ARGS__") && !m->variadic)
                error_at(t, "__VA_ARGS__ can only appear in the expansion of a C99 variadic macro");
        }
    }
    Token **bt = &m->body;
    for (Token *t = body_start; t != end; t = t->next) {
        *bt = tok_copy(t);
        m->body_last = *bt;
        bt = &(*bt)->next;
    }
    pp_digraphs(m->body); /* a body's %:%: is ##, <: is [ and so on (6.4.6) */
    /* the conversion above can spell '#' or '##' out of digraphs where the
     * checks did above saw '%' ':' and other pairs, so check the converted body too */
    if (m->function) {
        for (Token *t = m->body; t; t = t->next)
            if (t->kind == TK_PUNCT && t->len == 1 && t->loc[0] == '#'
                && (t->next == NULL || param_index(m, t->next) < 0))
                error_at(t, "'#' is not followed by a macro parameter");
    }
    if (m->body && m->body->len == 2 && !strncmp(m->body->loc, "##", 2))
        error_at(m->body, "'##' cannot appear at either end of a macro expansion");
    if (m->body_last && m->body_last->len == 2 && !strncmp(m->body_last->loc, "##", 2))
        error_at(m->body_last, "'##' cannot appear at either end of a macro expansion");
    macro_add(m);
    return NULL; /* no tokens out */
}

/* #undef NAME */
static Token *pp_undef(Token *hash, Token *tok, Token *end) {
    if (tok == end)
        error_at(hash, "no macro name given in #undef directive");
    if (tok->kind != TK_IDENT && tok->kind != TK_KEYWORD)
        error_at(tok, "macro names must be identifiers");
    if (tok_name(tok, "defined"))
        error_at(tok, "'defined' cannot be used as a macro name");
    if (tok->next != end)
        error_at(tok->next, "extra tokens at end of #undef directive");
    macro_remove(tok_spelling(tok));
    return NULL;
}

/* The -I DIRs (set once by pp_set_options, below). */
static char **dirs;
static int n_dirs;

static Token *pp_tokens(Token *tok);

static int include_depth;

/* #line's line offset and the __FILE__ override. */
static int pp_lineoff;
static char *pp_fileover;

/* The file's bytes, NUL-terminated; NULL when it does not exist. */
static char *read_include(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f || fseek(f, 0, SEEK_END) || (size_t)ftell(f) == (size_t)-1) {
        if (f)
            fclose(f);
        return NULL;
    }
    long len = ftell(f);
    rewind(f);
    if (len < 0) {
        fclose(f);
        return NULL;
    }
    /* a folder opens but does not read (EISDIR); probe before allocating, or
     * its huge ftell asks calloc for 2^63 bytes. */
    if (len) {
        char c;
        if (fread(&c, 1, 1, f) != 1) {
            fclose(f);
            return NULL;
        }
        rewind(f);
    }
    char *buf = xcalloc(1, (size_t)len + 1);
    if (len && fread(buf, 1, (size_t)len, f) != (size_t)len) {
        fclose(f);
        return NULL;
    }
    fclose(f);
    return buf;
}

/* the directory that holds b32cc's own headers: include/ next to the executable */
static char *own_dirs[1];
static int n_own_dirs = -1;
static void own_dirs_init(void) {
    if (n_own_dirs >= 0)
        return;
    char buf[4096];
    ssize_t n = readlink("/proc/self/exe", buf, sizeof buf - 1);
    n_own_dirs = 0;
    if (n < 0)
        return;
    buf[n] = '\0';
    char *s = strrchr(buf, '/');
    if (s)
        *s = '\0';
    char tmp[4400];
    snprintf(tmp, sizeof tmp, "%s/include", buf);
    own_dirs[n_own_dirs++] = xstrndup(tmp, strlen(tmp));
}

/* dir/file's path, read-checked; NULL when it does not exist. */
static char *try_path(const char *dir, const char *file) {
    size_t dlen = strlen(dir);
    int mid = dlen && dir[dlen - 1] != '/';
    char *p = xmalloc(dlen + (size_t)mid + strlen(file) + 1);
    memcpy(p, dir, dlen);
    if (mid)
        p[dlen] = '/';
    strcpy(p + dlen + (size_t)mid, file);
    char *probe_buf = read_include(p); /* an existence check only */
    if (!probe_buf)
        return NULL;
    free(probe_buf);
    return p;
}

/* #include "file" or <file>: the file is looked up in
 * the directory of the file that has the #include (the quoted form only), then the -I
 * directories, then b32cc's own headers. Its tokens, preprocessed with the same macros,
 * replace the directive. More than 200 nested includes: an error. */
/* a copy of the token list from tok to end (exclusive). */
static Token *tok_dup(Token *tok, Token *end) {
    Token *head = NULL, **tail = &head;
    for (Token *t = tok; t != end; t = t->next) {
        Token *c = tok_copy(t);
        *tail = c;
        tail = &c->next;
    }
    *tail = NULL;
    return head;
}

static Token *pp_expand_line(Token *tok); /* defined below (used by #include and #line) */

static Token *pp_include(Token *hash, Token *tok, Token *end, const char *here) {
    int quoted = tok->kind == TK_STR;
    int angle = tok->kind == TK_PUNCT && tok->len == 1 && tok->loc[0] == '<';
    if (!quoted && !angle) { /* any other form is first macro-expanded */
        tok = pp_expand_line(tok_dup(tok, end));
        quoted = tok && tok->kind == TK_STR;
        angle = tok && !quoted && tok->kind == TK_PUNCT && tok->len == 1 && tok->loc[0] == '<';
        if (!quoted && !angle)
            error_at(hash, "#include expects \"FILENAME\" or <FILENAME>");
    }
    char *name;
    if (quoted) {
        name = xstrndup(tok->loc + 1, (size_t)tok->len - 2);
    } else {
        int len = 0;
        int ok = 0;
        for (Token *t = tok->next; t->kind != TK_EOF; t = t->next) {
            if (t->at_bol)
                break;
            if (t->kind == TK_PUNCT && t->len == 1 && t->loc[0] == '>') {
                ok = 1;
                break;
            }
            len += t->len + (t->has_space ? 1 : 0);
        }
        if (!ok)
            error_at(hash, "#include expects \"FILENAME\" or <FILENAME>");
        name = xmalloc((size_t)len + 1);
        int p = 0;
        for (Token *t = tok->next;; t = t->next) {
            if (t->kind == TK_PUNCT && t->len == 1 && t->loc[0] == '>')
                break;
            if (t->has_space)
                name[p++] = ' ';
            memcpy(name + p, t->loc, (size_t)t->len);
            p += t->len;
        }
        name[p] = '\0';
    }
    if (!name[0]) /* an empty header name names the folder itself */
        error_at(hash, "empty file name");
    if (include_depth == 200)
        error_at(hash, "#include nested too deeply");
    char *path = NULL;
    if (quoted) {
        const char *slash = strrchr(here, '/');
        if (slash && slash > here) {
            char dir[4096];
            size_t dlen = (size_t)(slash - here);
            if (dlen >= sizeof dir)
                dlen = sizeof dir - 1;
            memcpy(dir, here, dlen);
            dir[dlen] = '\0';
            path = try_path(dir, name);
        } else {
            path = try_path(".", name);
        }
    }
    if (!path)
        for (int i = 0; i < n_dirs && !path; i++)
            path = try_path(dirs[i], name);
    if (!path) {
        own_dirs_init();
        for (int i = 0; i < n_own_dirs && !path; i++)
            path = try_path(own_dirs[i], name);
    }
    if (!path)
        error_at(hash, "'%s' file not found", name);
    char *src = read_include(path);
    if (!src)
        error_at(hash, "'%s' file not found", name);
    include_depth++;
    int sav_lineoff = pp_lineoff; /* the included file has its own lines and name */
    char *sav_fileover = pp_fileover;
    pp_lineoff = 0;
    pp_fileover = NULL;
    Token *it = pp_tokens(lex(path, src));
    free(src); /* phase2 copied it into the text the tokens point into */
    pp_lineoff = sav_lineoff;
    pp_fileover = sav_fileover;
    include_depth--;
    /* drop the eof at the end of the included list */
    if (it->kind == TK_EOF)
        return NULL;
    Token *last = it;
    while (last->next->kind != TK_EOF)
        last = last->next;
    last->next = NULL;
    return it;
}

/* #line N and #line N "file", after macro expansion. */
static Token *pp_line(Token *hash, Token *tok, Token *end) {
    Token *x = pp_expand_line(tok_dup(tok, end));
    /* a float after #line is not a positive integer either (is_float's bits) */
    if (!x || x->kind != TK_NUM || x->is_float)
        error_at(x ? x : hash, "'%.*s' after #line is not a positive integer",
                 x ? x->len : hash->len, x ? x->loc : hash->loc);
    pp_lineoff = (int)x->val - hash->line - 1; /* the next physical line is hash->line + 1 */
    if (x->next->kind == TK_STR) {
        free(pp_fileover);
        /* the name is the literal's decoded value (the escapes are done); __FILE__
         * escapes it again where it spells it (C99 6.10.8p2) */
        pp_fileover = x->next->str ? xstrndup(x->next->str, (size_t)x->next->str_len)
                                   : xstrndup(x->next->loc + 1, (size_t)x->next->len - 2);
    } /* #line N without a name keeps the earlier name (C99 6.10.8p2) */
    return NULL;
}

/* __DATE__ / __TIME__ as a string literal, computed once. */
static const char *pp_predef_str(const Token *tok) {
    static char *date, *timestr;
    time_t t = time(NULL);
    struct tm *d = localtime(&t);
    if (tok_name(tok, "__DATE__")) {
        static const char *mon[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
        if (!date)
            date = format("\"%s %2d %d\"", mon[d->tm_mon], d->tm_mday, 1900 + d->tm_year);
        return date;
    }
    if (!timestr)
        timestr = format("\"%02d:%02d:%02d\"", d->tm_hour, d->tm_min, d->tm_sec);
    return timestr;
}

/* C99 5.4.1 (and gcc's -dM names): the macros b32cc predefines beyond __FILE__ and
 * friends, with B32P4's values. The types agree with b32cc/include/stddef.h, stdint.h and
 * limits.h; float is IEEE single (32-bit), so __FLT_MIN__ is the least normal float. */
static const struct { const char *name; const char *value; } pp_predef_table[] = {
    {"__SIZE_TYPE__", "unsigned int"},
    {"__ILP32__", "1"}, /* ILP32 as gcc -m32, and its single-underscore name */
    {"_ILP32", "1"},
    {"__PTRDIFF_TYPE__", "int"},
    {"__INTPTR_TYPE__", "int"},
    {"__UINTPTR_TYPE__", "unsigned int"},
    {"__INTMAX_TYPE__", "long long"},
    {"__UINTMAX_TYPE__", "unsigned long long"},
    {"__CHAR_BIT__", "8"},
    {"__INT_MAX__", "2147483647"},
    {"__LONG_MAX__", "2147483647L"},
    {"__LONG_LONG_MAX__", "9223372036854775807LL"},
    {"__SIZEOF_CHAR__", "1"},
    {"__SIZEOF_SHORT__", "2"},
    {"__SIZEOF_INT__", "4"},
    {"__SIZEOF_LONG__", "4"},
    {"__SIZEOF_LONG_LONG__", "8"},
    {"__SIZEOF_POINTER__", "4"},
    {"__SIZEOF_FLOAT__", "4"},
    {"__SIZEOF_DOUBLE__", "8"},
    {"__FLT_MIN__", "1.17549435082228750797e-38f"},
    {"__INT8_TYPE__", "signed char"},
    {"__INT16_TYPE__", "short"},
    {"__INT32_TYPE__", "int"},
    {"__INT64_TYPE__", "long long"},
    {"__UINT8_TYPE__", "unsigned char"},
    {"__UINT16_TYPE__", "unsigned short"},
    {"__UINT32_TYPE__", "unsigned int"},
    {"__UINT64_TYPE__", "unsigned long long"},
    {"__INT_LEAST8_TYPE__", "signed char"},
    {"__INT_LEAST16_TYPE__", "short"},
    {"__INT_LEAST32_TYPE__", "int"},
    {"__INT_LEAST64_TYPE__", "long long"},
    {"__UINT_LEAST8_TYPE__", "unsigned char"},
    {"__UINT_LEAST16_TYPE__", "unsigned short"},
    {"__UINT_LEAST32_TYPE__", "unsigned int"},
    {"__UINT_LEAST64_TYPE__", "unsigned long long"},
    {"__INT_FAST8_TYPE__", "signed char"},
    {"__INT_FAST16_TYPE__", "int"},
    {"__INT_FAST32_TYPE__", "int"},
    {"__INT_FAST64_TYPE__", "long long"},
    {"__UINT_FAST8_TYPE__", "unsigned char"},
    {"__UINT_FAST16_TYPE__", "unsigned int"},
    {"__UINT_FAST32_TYPE__", "unsigned int"},
    {"__UINT_FAST64_TYPE__", "unsigned long long"},
};

static const char *pp_predef_table_get(const char *s, int n) {
    for (size_t i = 0; i < sizeof pp_predef_table / sizeof *pp_predef_table; i++) {
        const char *p = pp_predef_table[i].name;
        size_t j = 0;
        while (j < (size_t)n && p[j] == s[j])
            j++;
        if (j == (size_t)n && p[j] == '\0')
            return pp_predef_table[i].value;
    }
    return NULL;
}

/* a throwaway macro for the predefined macro the token names (NULL if none). */
static Macro *pp_predef_macro(const Token *tok) {
    /* every predefined name starts with "__": an identifier that does not is no
     * predefinition, and the checks below would each be a call */
    if (tok->len < 2 || tok->loc[0] != '_' || (tok->loc[1] != '_' && !tok_name(tok, "_ILP32")))
        return NULL; /* _ILP32 is the one predefined name without the double underscore */
    const char *value = NULL;
    if (tok_name(tok, "__FILE__")) {
        const char *file = pp_fileover ? pp_fileover : tok->file;
        size_t n = 2 + strlen(file);
        for (const char *p = file; *p; p++)
            if (*p == '"' || *p == '\\')
                n++;
        char *s = xmalloc(n + 1);
        int i = 0;
        s[i++] = '"';
        for (const char *p = file; *p; p++) {
            if (*p == '"' || *p == '\\')
                s[i++] = '\\';
            s[i++] = *p;
        }
        s[i++] = '"';
        s[i] = 0;
        value = s;
    } else if (tok_name(tok, "__LINE__"))
        value = format("%d", tok->line + pp_lineoff);
    else if (tok_name(tok, "__DATE__") || tok_name(tok, "__TIME__"))
        value = pp_predef_str(tok);
    else if (tok_name(tok, "__STDC__") || tok_name(tok, "__B32CC__") || tok_name(tok, "__B32P4__"))
        value = "1";
    else if (tok_name(tok, "__STDC_VERSION__"))
        value = "199901L";
    else if (tok_name(tok, "__STDC_HOSTED__"))
        value = "1"; /* hosted: libc has the whole C99 library */
    else
        value = pp_predef_table_get(tok->loc, tok->len);
    if (!value)
        return NULL;
    Macro *m = xcalloc(1, sizeof *m);
    m->name = tok_spelling(tok);
    Token *t = lex(tok->file, value);
    m->body = t;
    while (t->next->kind != TK_EOF)
        t = t->next;
    t->next = NULL;
    return m;
}

/* is the name defined? (a macro, or one of the predefined ones) */
static int name_is_defined(const char *s, int n) {
    static const char *const predef[] = {"__FILE__", "__LINE__", "__DATE__", "__TIME__",
                                          "__STDC__", "__STDC_VERSION__", "__STDC_HOSTED__",
                                          "__B32CC__", "__B32P4__"};
    for (size_t i = 0; i < sizeof predef / sizeof *predef; i++) {
        const char *p = predef[i];
        int j = 0;
        while (j < n && p[j] == s[j])
            j++;
        if (j == n && p[j] == '\0')
            return 1;
    }
    return pp_predef_table_get(s, n) != NULL || macro_get_n(s, n) != NULL;
}

/* #if / #elif constant expressions: 64-bit, with a flag for unsigned. */
struct IVal {
    uint64_t v;
    int un; /* 1: uint64_t, 0: int64_t */
};

struct IfExpr {
    Token *tok;
    int no_zero; /* a division by zero in an operand that is not evaluated (short-circuit) */
};

static struct IVal pp_if_ternary(struct IfExpr *e); /* the condition's entry; defined below */

static int if_op(const Token *t, const char *s) {
    return t->kind == TK_PUNCT && t->len == (int)strlen(s) && !strncmp(t->loc, s, (size_t)t->len);
}

/* The usual arithmetic conversions (C99 6.3.1.8): the signed becomes the unsigned. */
static int if_un(struct IVal a, struct IVal b) {
    return a.un || b.un;
}

static void if_fail_comma(const Token *t) {
    error_at(t, "comma operator in operand of #if");
}

static struct IVal pp_if_primary(struct IfExpr *e) {
    Token *t = e->tok;
    struct IVal v;
    if (t->kind == TK_PUNCT && t->len == 1 && t->loc[0] == '(') {
        e->tok = t->next;
        v = pp_if_ternary(e);
        if (!if_op(e->tok, ")")) {
            if (e->tok->kind == TK_PUNCT && e->tok->len == 1 && e->tok->loc[0] == ',')
                if_fail_comma(e->tok);
            error_at(e->tok, "#if with no expression");
        }
        e->tok = e->tok->next;
        return v;
    }
    if (t->kind == TK_NUM) {
        /* 6.10.1p1 - a float is not an integer expression; "0x"/"0b" alone is
         * a valueless pp-number, not a constant (the lexer lets it through) */
        if (t->is_float)
            error_at(t, "floating constant in preprocessor expression");
        if (t->len == 2 && (t->loc[1] == 'x' || t->loc[1] == 'X'
                || t->loc[1] == 'b' || t->loc[1] == 'B'))
            error_at(t, "invalid suffix on integer constant");
        int un = 0;
        for (int i = 0; i < t->len; i++) /* the u/U suffix (the Ls don't change the value) */
            if (t->loc[i] == 'u' || t->loc[i] == 'U')
                un = 1;
        if (!un && (t->too_big || t->val > (uint64_t)INT64_MAX))
            un = 1;
        v.v = t->val;
        v.un = un;
        e->tok = t->next;
        return v;
    }
    if (t->kind == TK_CHAR) {
        v.v = t->val;
        v.un = 0;
        e->tok = t->next;
        return v;
    }
    if (t->kind == TK_IDENT || t->kind == TK_KEYWORD) { /* the left identifiers are 0 */
        v.v = 0;
        v.un = 0;
        e->tok = t->next;
        return v;
    }
    if (t->kind == TK_PUNCT && t->len == 1 && t->loc[0] == ',')
        if_fail_comma(t);
    error_at(t, "invalid token in #if");
}

static struct IVal pp_if_unary(struct IfExpr *e) {
    Token *t = e->tok;
    if (t->kind == TK_PUNCT && t->len == 1) {
        char c = t->loc[0];
        if (c == '+' || c == '-' || c == '~' || c == '!') {
            if (t->next->kind == TK_EOF)
                error_at(t, "operator '%c' has no right operand", c);
            e->tok = t->next;
            struct IVal v = pp_if_unary(e);
            if (c == '+')
                return v;
            if (c == '-')
                return (struct IVal){0 - v.v, v.un}; /* two's complement; wraps in 64 bits */
            if (c == '~')
                return (struct IVal){~v.v, v.un};
            return (struct IVal){v.v ? 0 : 1, 0};
        }
    }
    return pp_if_primary(e);
}

static struct IVal pp_if_mul(struct IfExpr *e) {
    struct IVal v = pp_if_unary(e);
    for (;;) {
        Token *t = e->tok;
        char c;
        if (if_op(t, "*"))
            c = '*';
        else if (if_op(t, "/"))
            c = '/';
        else if (if_op(t, "%"))
            c = '%';
        else
            break;
        if (t->next->kind == TK_EOF)
            error_at(t, "operator '%c' has no right operand", c);
        Token *zt = t->next; /* where the right operand is (where its zero is) */
        e->tok = t->next;
        struct IVal r = pp_if_unary(e);
        int un = if_un(v, r);
        if ((c == '/' || c == '%') && r.v == 0) {
            if (!e->no_zero)
                error_at(zt, "division by zero in #if");
            v.v = 0; /* not evaluated: the value never reaches outside */
            v.un = un;
        } else if (!un && r.v == (uint64_t)-1 && v.v == (uint64_t)INT64_MIN) {
            /* gcc's results, no trap: INT64_MIN / -1 wraps to INT64_MIN, % -1 is 0 */
            v.v = c == '/' ? v.v : 0;
        } else if (c == '*')
            v.v = v.v * r.v;
        else if (c == '/')
            v.v = un ? v.v / r.v : (uint64_t)((int64_t)v.v / (int64_t)r.v);
        else
            v.v = un ? v.v % r.v : (uint64_t)((int64_t)v.v % (int64_t)r.v);
        v.un = un;
    }
    return v;
}

static struct IVal pp_if_add(struct IfExpr *e) {
    struct IVal v = pp_if_mul(e);
    for (;;) {
        Token *t = e->tok;
        char c;
        if (if_op(t, "+"))
            c = '+';
        else if (if_op(t, "-"))
            c = '-';
        else
            break;
        if (t->next->kind == TK_EOF)
            error_at(t, "operator '%c' has no right operand", c);
        e->tok = t->next;
        struct IVal r = pp_if_mul(e);
        v.v = c == '+' ? v.v + r.v : v.v - r.v; /* wraps in 64 bits, signed or unsigned */
        v.un = if_un(v, r);
    }
    return v;
}

static struct IVal pp_if_shift(struct IfExpr *e) {
    struct IVal v = pp_if_add(e);
    for (;;) {
        Token *t = e->tok;
        const char *s;
        if (if_op(t, "<<"))
            s = "<<";
        else if (if_op(t, ">>"))
            s = ">>";
        else
            break;
        if (t->next->kind == TK_EOF)
            error_at(t, "operator '%s' has no right operand", s);
        e->tok = t->next;
        struct IVal r = pp_if_add(e);
        int un = if_un(v, r);
        if (s[0] == '<')
            v.v = v.v << (r.v & 63);
        else if (un)
            v.v = v.v >> (r.v & 63);
        else
            v.v = (uint64_t)((int64_t)v.v >> (int)(r.v & 63)); /* arithmetic */
        v.un = un;
    }
    return v;
}

static struct IVal pp_if_rel(struct IfExpr *e) {
    struct IVal v = pp_if_shift(e);
    for (;;) {
        Token *t = e->tok;
        const char *s = NULL;
        if (if_op(t, "<"))
            s = "<";
        else if (if_op(t, ">"))
            s = ">";
        else if (if_op(t, "<="))
            s = "<=";
        else if (if_op(t, ">="))
            s = ">=";
        else
            break;
        if (t->next->kind == TK_EOF)
            error_at(t, "operator '%s' has no right operand", s);
        e->tok = t->next;
        struct IVal r = pp_if_shift(e);
        int un = if_un(v, r);
        uint64_t x = v.v, y = r.v;
        int r_;
        if (un)
            r_ = s[0] == '<' ? (s[1] == '=' ? x <= y : x < y) : (s[1] == '=' ? x >= y : x > y);
        else
            r_ = s[0] == '<' ? (s[1] == '=' ? (int64_t)x <= (int64_t)y : (int64_t)x < (int64_t)y)
                             : (s[1] == '=' ? (int64_t)x >= (int64_t)y : (int64_t)x > (int64_t)y);
        v.v = (uint64_t)r_;
        v.un = 0;
    }
    return v;
}

static struct IVal pp_if_eq(struct IfExpr *e) {
    struct IVal v = pp_if_rel(e);
    for (;;) {
        Token *t = e->tok;
        const char *s;
        if (if_op(t, "=="))
            s = "==";
        else if (if_op(t, "!="))
            s = "!=";
        else
            break;
        if (t->next->kind == TK_EOF)
            error_at(t, "operator '%s' has no right operand", s);
        e->tok = t->next;
        struct IVal r = pp_if_rel(e);
        int un = if_un(v, r);
        int eq = un ? v.v == r.v : (int64_t)v.v == (int64_t)r.v;
        v.v = s[0] == '!' ? !eq : eq; /* "==" or "!=" */
        v.un = 0;
    }
    return v;
}

static struct IVal if_bits(struct IVal a, struct IVal b, int op) {
    struct IVal v;
    v.v = op == '&' ? a.v & b.v : op == '^' ? a.v ^ b.v : a.v | b.v;
    v.un = if_un(a, b);
    return v;
}

static struct IVal pp_if_band(struct IfExpr *e) {
    struct IVal v = pp_if_eq(e);
    for (;;) {
        Token *t = e->tok;
        if (!if_op(t, "&"))
            break;
        if (t->next->kind == TK_EOF)
            error_at(t, "operator '&' has no right operand");
        e->tok = t->next;
        v = if_bits(v, pp_if_eq(e), '&');
    }
    return v;
}

static struct IVal pp_if_bxor(struct IfExpr *e) {
    struct IVal v = pp_if_band(e);
    for (;;) {
        Token *t = e->tok;
        if (!if_op(t, "^"))
            break;
        if (t->next->kind == TK_EOF)
            error_at(t, "operator '^' has no right operand");
        e->tok = t->next;
        v = if_bits(v, pp_if_band(e), '^');
    }
    return v;
}

static struct IVal pp_if_bor(struct IfExpr *e) {
    struct IVal v = pp_if_bxor(e);
    for (;;) {
        Token *t = e->tok;
        if (!if_op(t, "|"))
            break;
        if (t->next->kind == TK_EOF)
            error_at(t, "operator '|' has no right operand");
        e->tok = t->next;
        v = if_bits(v, pp_if_bxor(e), '|');
    }
    return v;
}

static struct IVal pp_if_land(struct IfExpr *e) {
    struct IVal v = pp_if_bor(e);
    for (;;) {
        Token *t = e->tok;
        if (!if_op(t, "&&"))
            break;
        if (t->next->kind == TK_EOF)
            error_at(t, "operator '&&' has no right operand");
        e->tok = t->next;
        int keep_zero = e->no_zero;
        e->no_zero = keep_zero || v.v == 0; /* the right side is evaluated only then */
        struct IVal r = pp_if_bor(e);
        e->no_zero = keep_zero;
        v.v = v.v != 0 && r.v != 0;
        v.un = 0;
    }
    return v;
}

static struct IVal pp_if_lor(struct IfExpr *e) {
    struct IVal v = pp_if_land(e);
    for (;;) {
        Token *t = e->tok;
        if (!if_op(t, "||"))
            break;
        if (t->next->kind == TK_EOF)
            error_at(t, "operator '||' has no right operand");
        e->tok = t->next;
        int keep_zero = e->no_zero;
        e->no_zero = keep_zero || v.v != 0; /* the right side is evaluated only then */
        struct IVal r = pp_if_land(e);
        e->no_zero = keep_zero;
        v.v = v.v != 0 || r.v != 0;
        v.un = 0;
    }
    return v;
}

static struct IVal pp_if_ternary(struct IfExpr *e) {
    struct IVal v = pp_if_lor(e);
    Token *t = e->tok;
    if (if_op(t, "?")) {
        if (t->next->kind == TK_EOF)
            error_at(t, "operator '?' has no right operand");
        e->tok = t->next;
        int keep_zero = e->no_zero;
        e->no_zero = keep_zero || v.v == 0; /* only the taken side is evaluated */
        struct IVal a = pp_if_ternary(e);
        e->no_zero = keep_zero || v.v != 0;
        if (!if_op(e->tok, ":"))
            error_at(e->tok, "#if with no expression");
        e->tok = e->tok->next;
        struct IVal b = pp_if_ternary(e);
        e->no_zero = keep_zero;
        v.v = v.v != 0 ? a.v : b.v;
        v.un = if_un(a, b);
    }
    return v;
}

/* one line's tokens macro-expanded as if they were a whole file; NULL when empty. */
static Token *pp_expand_line(Token *tok) {
    if (!tok)
        return NULL;
    Token *head = tok_dup(tok, NULL);
    Token *eof = xcalloc(1, sizeof *eof);
    eof->kind = TK_EOF;
    eof->file = tok->file;
    eof->line = tok->line;
    Token *t;
    for (t = head; t->next; t = t->next) ;
    t->next = eof; /* the eof ends the list, as the evaluator wants */
    Token *out = pp_tokens(head);
    if (out->kind == TK_EOF) /* it expanded to nothing */
        return NULL;
    return out;
}

/* defined NAME and defined ( NAME ) become the tokens 1 or 0 (the first pass). */
static Token *pp_if_defined(Token *tok, Token *end) {
    Token *head = NULL, **tail = &head;
    static const char zero = '0', one = '1';
    for (Token *t = tok; t != end; t = t->next) {
        if (tok_name(t, "defined")) {
            Token *n = t->next;
            int v;
            if (n->kind == TK_IDENT || n->kind == TK_KEYWORD) { /* a keyword is an identifier here */
                v = name_is_defined(n->loc, n->len);
                t = n;
            } else if (n->kind == TK_PUNCT && n->len == 1 && n->loc[0] == '(') {
                Token *id = n->next;
                if ((id->kind != TK_IDENT && id->kind != TK_KEYWORD) || id->next->kind != TK_PUNCT
                    || id->next->len != 1 || id->next->loc[0] != ')')
                    error_at(t, "operator 'defined' requires an identifier");
                v = name_is_defined(id->loc, id->len);
                t = id->next;
            } else
                error_at(t, "operator 'defined' requires an identifier");
            Token *c = tok_alloc();
            c->kind = TK_NUM;
            c->loc = v ? &one : &zero;
            c->len = 1;
            c->val = (uint64_t)v;
            c->file = t->file;
            c->line = t->line;
            *tail = c;
            tail = &c->next;
            continue;
        }
        Token *c = tok_copy(t);
        *tail = c;
        tail = &c->next;
    }
    *tail = NULL;
    return head;
}

/* the #if/#elif condition: defined, expand, the left identifiers 0, evaluated. */
static int pp_if_value(Token *pos, Token *tok, Token *end) {
    Token *l = pp_if_defined(tok, end);
    Token *x = pp_expand_line(l);
    if (!x)
        error_at(pos, "#if with no expression");
    for (Token *t = x; t; t = t->next)
        if (t->kind == TK_IDENT || t->kind == TK_KEYWORD) {
            t->kind = TK_NUM;
            t->val = 0;
        }
    struct IfExpr e = {x, 0};
    struct IVal v = pp_if_ternary(&e);
    if (e.tok->kind != TK_EOF) {
        if (e.tok->kind == TK_PUNCT && e.tok->len == 1 && e.tok->loc[0] == ',')
            if_fail_comma(e.tok);
        error_at(e.tok, "invalid token in #if");
    }
    return v.v != 0;
}

/* #ifdef NAME / #ifndef NAME. In a skipped group only the nesting is tracked; the name
 * and the extra tokens are not checked. */
static struct Cond *pp_cond_if(Token *hash, Token *end, struct Cond *cond, int defined_is_true) {
    Token *name = hash->next->next; /* after the #ifdef/#ifndef */
    const char *dir = defined_is_true ? "ifdef" : "ifndef";
    int missing = 0;
    if (cond_active(cond)) {
        if (name == end)
            missing = 1;
        else {
            if (name->next != end)
                error_at(name->next, "extra tokens at end of #%s directive", dir);
            /* #ifdef 3 - a name that is not an identifier is refused (6.10.1p2) */
            if (name->kind != TK_IDENT && name->kind != TK_KEYWORD)
                error_at(name, "macro names must be identifiers");
        }
    }
    int defined = 0;
    /* a keyword is an identifier to the preprocessor (6.10.3, 6.4.1) */
    int ident = name != end && (name->kind == TK_IDENT || name->kind == TK_KEYWORD);
    if (ident)
        defined = name_is_defined(name->loc, name->len);
    struct Cond *c = xcalloc(1, sizeof *c);
    c->parent = cond;
    c->active = cond_active(cond) && ident && (defined_is_true ? defined : !defined);
    c->taken = 0;
    c->any_taken = c->active;
    c->start = hash;
    if (missing)
        error_at(hash, "no macro name given in #%s directive", dir);
    return c;
}

/* #if EXPR: the condition is evaluated only in a group whose parent is active. */
static struct Cond *pp_cond_ifexpr(Token *hash, Token *end, struct Cond *cond) {
    int v = 0;
    if (cond_active(cond))
        v = pp_if_value(hash, hash->next->next, end);
    struct Cond *c = xcalloc(1, sizeof *c);
    c->parent = cond;
    c->active = cond_active(cond) && v;
    c->taken = 0;
    c->any_taken = c->active;
    c->start = hash;
    return c;
}

/* #elif EXPR: evaluated only if no prior group was taken and the parent is active. */
static struct Cond *pp_cond_elif(Token *hash, Token *end, struct Cond *cond) {
    if (!cond)
        error_at(hash, "#elif without #if");
    if (cond->taken)
        error_at(hash, "#elif after #else");
    if (cond_active(cond->parent)) {
        if (cond->any_taken)
            cond->active = 0; /* a prior group of the #if was taken */
        else {
            cond->active = pp_if_value(hash, hash->next->next, end);
            cond->any_taken = cond->active;
        }
    }
    return cond;
}

static struct Cond *pp_cond_else(Token *hash, Token *end, struct Cond *cond) {
    if (!cond)
        error_at(hash, "#else without #if");
    if (cond->taken)
        error_at(hash, "#else after #else");
    if (cond_active(cond->parent) && hash->next->next != end)
        error_at(hash->next->next, "extra tokens at end of #else directive");
    /* C99 6.10.1p6: only the first group whose condition is true is processed: a
     * taken group (then #else) skips this one too. */
    if (cond->any_taken)
        cond->active = 0;
    else {
        cond->active = cond_active(cond->parent);
        cond->any_taken = cond->active;
    }
    cond->taken = 1;
    return cond;
}

static struct Cond *pp_cond_endif(Token *hash, Token *end, struct Cond *cond) {
    if (!cond)
        error_at(hash, "#endif without #if");
    if (cond_active(cond->parent) && hash->next->next != end)
        error_at(hash->next->next, "extra tokens at end of #endif directive");
    return cond->parent;
}

/* #error tokens: error: #error tokens (the spellings joined as in #include <...>). */
static void pp_error(Token *hash, Token *tok, Token *end) {
    int len = 6; /* "#error" */
    for (Token *t = tok; t != end; t = t->next)
        len += t->len + (t->has_space ? 1 : 0);
    char *s = xmalloc((size_t)len + 1);
    int p = 0;
    memcpy(s + p, "#error", 6);
    p += 6;
    for (Token *t = tok; t != end; t = t->next) {
        if (t->has_space)
            s[p++] = ' ';
        memcpy(s + p, t->loc, (size_t)t->len);
        p += t->len;
    }
    s[p] = '\0';
    error_at(hash, "%s", s);
}

/* A directive line: hash is the # at the start of the line, end the first at_bol token (or
 * the eof) after it. The line's tokens replace the directive; most produce no tokens.
 * condp is the conditional groups; the conditional directives are tracked even in a
 * skipped group, the other ones are dropped unread there. */
static Token *pp_directive(Token *hash, Token *end, struct Cond **condp) {
    Token *name = hash->next;
    if (name == end)
        return NULL; /* # alone is the null directive */
    if (tok_name(name, "if") || tok_name(name, "elif")) {
        *condp = tok_name(name, "if") ? pp_cond_ifexpr(hash, end, *condp) : pp_cond_elif(hash, end, *condp);
        return NULL;
    }
    if (tok_name(name, "ifdef") || tok_name(name, "ifndef")) {
        *condp = pp_cond_if(hash, end, *condp, tok_name(name, "ifdef"));
        return NULL;
    }
    if (tok_name(name, "else")) {
        *condp = pp_cond_else(hash, end, *condp);
        return NULL;
    }
    if (tok_name(name, "endif")) {
        *condp = pp_cond_endif(hash, end, *condp);
        return NULL;
    }
    if (!cond_active(*condp))
        return NULL;
    if (name->kind != TK_IDENT && name->kind != TK_KEYWORD)
        error_at(name, "invalid preprocessing directive #%.*s", name->len, name->loc);
    if (tok_name(name, "define"))
        return pp_define(hash, name->next, end);
    if (tok_name(name, "undef"))
        return pp_undef(hash, name->next, end);
    if (tok_name(name, "include"))
        return pp_include(hash, name->next, end, name->file);
    if (tok_name(name, "line"))
        return pp_line(hash, name->next, end);
    if (tok_name(name, "error"))
        pp_error(hash, name->next, end);
    if (tok_name(name, "pragma"))
        return NULL;
    error_at(name, "invalid preprocessing directive #%.*s", name->len, name->loc);
    return NULL;
}

/* the names that are in both hide sets. */
static HideSet *hs_and(HideSet *a, HideSet *b) {
    HideSet *hs = NULL;
    for (HideSet *x = a; x; x = x->next)
        if (hs_has_n(b, x->name, (int)strlen(x->name)))
            hs = hs_add(hs, x->name);
    return hs;
}

/* the names that are in either hide set (the set a result token already carries, plus
 * the new one, so a token that came from an argument keeps what its argument hid). */
static HideSet *hs_or(HideSet *a, HideSet *b) {
    HideSet *hs = a;
    for (HideSet *x = b; x; x = x->next)
        if (!hs_has_n(a, x->name, (int)strlen(x->name)))
            hs = hs_add(hs, x->name);
    return hs;
}

/* s is a single valid preprocessing token (an identifier, a number, a literal, or one
 * of C99's punctuators). */
static int pp_single_token(const char *s, int n) {
    if (n <= 0)
        return 0;
    char c0 = s[0];
    /* L"..." and L'...' are one literal token too (C99 6.10.3.3, the wide paste) */
    int wide = c0 == 'L' && n > 1 && (s[1] == '"' || s[1] == '\'') ? 2 : 0;
    int id = !wide && (c0 == '_' || (c0 >= 'a' && c0 <= 'z') || (c0 >= 'A' && c0 <= 'Z'));
    if (id) {
        for (int i = 1; i < n; i++) {
            char c = s[i];
            if (c != '_' && (c < 'a' || c > 'z') && (c < 'A' || c > 'Z') && (c < '0' || c > '9'))
                return 0;
        }
        return 1;
    }
    if (wide || c0 == '"' || c0 == '\'') {
        int i = wide ? 2 : 1;
        char q = s[i - 1];
        while (i < n) {
            if (s[i] == '\\')
                i += 2;
            else if (s[i] == q)
                return i + 1 == n;
            else
                i++;
        }
        return 0;
    }
    if ((c0 >= '0' && c0 <= '9') || (c0 == '.' && n > 1 && s[1] >= '0' && s[1] <= '9')) {
        /* a pp-number (C99 6.8.3.1): digits, letters and periods; ".5" pastes too.
         * '_' too, and a sign only right after e E p P and before a digit
         * (1e+5, 1.2e ## +3, 1 ## _x) */
        for (int i = c0 == '.' ? 2 : 1; i < n; i++) {
            char c = s[i];
            if (c == '_' || c == '.' || (c >= '0' && c <= '9') ||
                (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))
                continue;
            if (c == '+' || c == '-') {
                /* a sign right after e E p P: with a digit after it, or at the end when the
                 * rest of the number arrives later (1.2e ## +3) */
                if ((s[i - 1] != 'e' && s[i - 1] != 'E' && s[i - 1] != 'p' && s[i - 1] != 'P') ||
                    (i + 1 < n && (s[i + 1] < '0' || s[i + 1] > '9')))
                    return 0;
                continue;
            }
            return 0;
        }
        return 1;
    }
    static const char *puncts[] = {"!=", "&&", "||", "<<=", ">>=", "<<", ">>", "<=", ">=", "++", "--",
                                   "->", "...", "+=", "-=", "*=", "/=", "%=", "&=", "^=",
                                   "|=", "#", "##", "!", "&", "|", "^", "~", "*", "+", "-",
                                   "/", "%", "<", ">", "=", ",", "?", ":", ";", "(", ")",
                                   "[", "]", "{", "}", ".",
                                   /* the digraph spellings (6.4.6) are tokens too,
                                    * so they may be pasted (cat(%,:), cat(<,:)) */
                                   "%:", "<:", ":>", "<%", "%>", "<:/"};
    for (size_t i = 0; i < sizeof puncts / sizeof *puncts; i++)
        if ((int)strlen(puncts[i]) == n && !strncmp(puncts[i], s, (size_t)n))
            return 1;
    return 0;
}

/* 6.4.6 - the digraphs. Two adjacent punctuator tokens become the one character
 * they spell; %:%: becomes ##. Pasted digraphs (cat(%,:)) are single tokens and stay. */
static void pp_digraphs(Token *head) {
    for (Token *t = head; t && t->kind != TK_EOF; t = t->next) {
        if (t->kind != TK_PUNCT || t->next == NULL || t->next->kind != TK_PUNCT || t->len != 1 || t->next->len != 1)
            continue;
        Token *n = t->next;
        char a = t->loc[0], b = n->loc[0];
        if (a == '%' && b == ':' && n->next && n->next->next
            && n->next->kind == TK_PUNCT && n->next->len == 1 && n->next->loc[0] == '%'
            && n->next->next->kind == TK_PUNCT && n->next->next->len == 1 && n->next->next->loc[0] == ':') {
            t->loc = "##";
            t->len = 2;
            t->next = n->next->next->next;
            continue;
        }
        const char *to = 0;
        if (a == '<' && b == ':') to = "[";
        else if (a == ':' && b == '>') to = "]";
        else if (a == '<' && b == '%') to = "{";
        else if (a == '%' && b == '>') to = "}";
        else if (a == '%' && b == ':') to = "#";
        if (to) {
            char *sp = xmalloc(3); /* the spelling as written, for # (6.10.3.2) */
            sp[0] = a;
            sp[1] = b;
            sp[2] = 0;
            t->digraph = sp;
            t->loc = to;
            t->len = 1;
            t->next = n->next;
        }
    }
}

/* the left and right pasted together: one new token (the error when it is not),
 * with the left's position and spacing; a paste does not paste again. */
static Token *pp_paste_two(Token *l, Token *r, const Token *pos) {
    size_t n = (size_t)l->len + (size_t)r->len;
    char *s = xmalloc(n + 1);
    memcpy(s, l->loc, (size_t)l->len);
    memcpy(s + l->len, r->loc, (size_t)r->len);
    s[n] = 0;
    if (!pp_single_token(s, (int)n))
        error_at(pos, "pasting \"%.*s\" and \"%.*s\" does not give a valid preprocessing token",
                 l->len, l->loc, r->len, r->loc);
    Token *toks = lex(pos->file, s);
    if (toks->kind != TK_EOF && toks->next->kind != TK_EOF && toks->next->next
        && toks->next->next->kind == TK_EOF) {
        /* a digraph ("%:" or "<:") lexes as its two characters; the paste is one
         * token spanning both spellings, like gcc's */
        toks->len = (int)n;
        toks->next = NULL;
    } else if (toks->kind == TK_EOF || toks->next->kind != TK_EOF)
        fatal("internal: a paste lexed to more than one token");
    Token *p = toks;
    p->next = NULL;
    p->file = l->file;
    p->line = l->line;
    p->col = l->col;
    p->has_space = l->has_space;
    p->at_bol = l->at_bol;
    p->splice = 0;
    return p;
}

/* the ## of a substitution list, pasted left to right, one adjacent token per side;
 * an empty side (a placemarker, or nothing) leaves the other alone, and
 * the ## and the markers are dropped. */
static Token *pp_paste_pass(Token *head, const Token *pos) {
    Token *prev = NULL;
    Token **plink = &head; /* the link pointing to prev */
    Token *t = head;
    Token **tl = &head; /* the link pointing to t */
    while (t) {
        if (t->kind == TK_PUNCT && t->len == 2 && !strncmp(t->loc, "##", 2) && t->splice) {
            Token *l = prev;
            Token *r = t->next;
            int le = !l || l->marker; /* the left side is empty */
            int re = !r || r->marker; /* the right side is empty */
            if (le && re) {
                Token *after = r ? r->next : NULL;
                *plink = after; /* the ## and both (empty) sides are dropped */
                prev = NULL;
                tl = plink;
                t = after;
                continue;
            }
            if (le) {
                *plink = r; /* the ## (and the left marker) is dropped, r stays */
                prev = NULL;
                tl = plink;
                t = r;
                continue;
            }
            if (re) {
                l->next = r ? r->next : NULL; /* the ## (and the right marker) is dropped, l stays */
                tl = &l->next;
                t = l->next;
                continue;
            }
            Token *p = pp_paste_two(l, r, pos); /* l, ## and r become one token */
            *plink = p;
            p->next = r->next;
            prev = p;
            /* plink still points to the link that now points to p */
            tl = &p->next;
            t = p->next;
            continue;
        }
        Token *next = t->next;
        prev = t;
        plink = tl;
        tl = &t->next;
        t = next;
    }
    return head;
}

/* the argument as a string literal: a new STR token, the tokens' spellings with a
 * space between two of them when the second has has_space, and \", doubled inside the
 * string and char literals. */
static Token *pp_stringize(Token *arg, const Token *pos) {
    size_t n = 2; /* the two quotes */
    for (Token *t = arg; t; t = t->next) {
        int len = t->digraph ? 2 : t->len; /* a digraph stringizes as written */
        const char *sp = t->digraph ? t->digraph : t->loc;
        n += (size_t)len;
        if (t != arg && (t->has_space || t->at_bol))
            n++;
        if (t->kind == TK_STR || t->kind == TK_CHAR) {
            for (int i = 0; i < len; i++)
                if (sp[i] == '"' || sp[i] == '\\')
                    n++;
        }
    }
    char *s = xmalloc(n + 1);
    size_t i = 0;
    s[i++] = '"';
    for (Token *t = arg; t; t = t->next) {
        int len = t->digraph ? 2 : t->len; /* as counted */
        const char *sp = t->digraph ? t->digraph : t->loc;
        if (t != arg && (t->has_space || t->at_bol))
            s[i++] = ' ';
        for (int k = 0; k < len; k++) {
            char c = sp[k];
            if ((t->kind == TK_STR || t->kind == TK_CHAR) && (c == '"' || c == '\\'))
                s[i++] = '\\';
            s[i++] = c;
        }
    }
    s[i++] = '"';
    s[i] = 0;
    Token *toks = lex(pos->file, s);
    if (toks->kind != TK_STR || toks->next->kind != TK_EOF)
        fatal("internal: a stringize didn't give a string");
    toks->next = NULL;
    toks->splice = 0;
    return toks;
}

/* a copy of the argument's tokens (their hide sets and positions kept). */
static Token *pp_arg_copies(Token *arg) {
    Token *head = NULL, **tail = &head;
    for (Token *t = arg; t; t = t->next) {
        Token *c = tok_copy(t);
        c->hideset = t->hideset;
        *tail = c;
        tail = &c->next;
    }
    return head;
}

/* the argument's tokens, fully macro-expanded on their own, as if they were a whole
 * file (their hide sets kept for the expansion). */
/* an argument's prescan does not yet know whether its tokens will
 * only be stringified or pasted, so a pp-number that is no constant is not an error here;
 * the error belongs to the output, where a token that survives is reported. */
static int pp_prescanning;

static Token *pp_expand_arg(Token *arg) {
    if (!arg)
        return NULL;
    Token *head = pp_arg_copies(arg);

    Token *e = xcalloc(1, sizeof *e);
    e->kind = TK_EOF;
    e->file = arg->file;
    e->line = arg->line;
    Token **tail = &head;
    while (*tail)
        tail = &(*tail)->next;
    *tail = e;
    int presc = pp_prescanning;
    pp_prescanning = 1;
    Token *out = pp_tokens(head);
    pp_prescanning = presc;
    if (!out || out->kind == TK_EOF)
        return NULL; /* the argument expanded to nothing */
    Token *last = out;
    while (last->next && last->next->kind != TK_EOF)
        last = last->next;
    last->next = NULL;
    return out;
}

/* the arguments of the call. open is the ( right after the name and end the first
 * at_bol token (or the eof) after the name's line. Returns the argument lists (as written,
 * copied; for a variadic macro, the last is the one from ... on, commas included), their
 * number, and the token after the ); it reports the errors, too. */
static Token **pp_read_args(const Macro *m, const Token *name, Token *open, int *pnargs,
                            Token **pafter, Token **pclose) {
    int n = m->nparams; /* the named parameters */
    int slots = n + (m->variadic ? 1 : 0);
    Token **args = xmalloc((size_t)(slots ? slots : 1) * sizeof *args);
    for (int i = 0; i < (slots ? slots : 1); i++)
        args[i] = NULL;
    int slot = 0; /* the slot being filled, from 0 */
    int commas = 0, any = 0, depth = 1;
    Token *tok = open->next;
    for (;;) {
        if (tok->kind == TK_EOF ||
            (tok->kind == TK_PUNCT && tok->at_bol && tok->len == 1 && tok->loc[0] == '#'))
            error_at(name, "unterminated argument list invoking macro '%s'", m->name);
        if (tok->kind == TK_PUNCT && tok->len == 1 && tok->loc[0] == '(') {
            depth++;
        } else if (tok->kind == TK_PUNCT && tok->len == 1 && tok->loc[0] == ')') {
            depth--;
            if (depth == 0) {
                *pafter = tok->next;
                *pclose = tok; /* the ) itself: its hide set is the one that matters */
                break;
            }
        } else if (depth == 1 && tok->kind == TK_PUNCT && tok->len == 1 && tok->loc[0] == ',') {
            if (m->variadic ? slot < n : slot < n - 1) {
                commas++;
                slot++; /* a new argument starts */
                tok = tok->next;
                continue;
            }
            if (!m->variadic)
                commas++; /* too many: it is counted for the error, kept in the last slot */
            /* a comma of the variadic rest (or an excess one): appended like the rest */
        }
        any = 1;
        Token *c = tok_copy(tok);
        c->hideset = tok->hideset;
        Token **t = &args[slot];
        while (*t)
            t = &(*t)->next;
        *t = c;
        tok = tok->next;
    }
    /* how many arguments the invocation gave (a call like F() gives one empty one, or
     * none for a macro with no parameter) */
    int given = (n == 0 && commas == 0 && !any && !m->variadic) ? 0 : commas + 1;
    if (m->variadic) {
        if (given < n)
            error_at(name, "macro '%s' requires %d arguments, but only %d given",
                     m->name, n + 1, given);
    } else {
        if (given < n)
            error_at(name, "macro '%s' requires %d arguments, but only %d given",
                     m->name, n, given);
        if (given > n)
            error_at(name, "macro '%s' passed %d arguments, but takes just %d",
                     m->name, given, n);
    }
    for (int i = 0; i < slots; i++)
        if (!args[i])
            args[i] = NULL;
    *pnargs = slots;
    return args;
}

/* the call's replacement: the body with the parameters substituted and the ## pasted,
 * every token with the name's file and line except the arguments' (the hide set is set by
 * the caller), or NULL for the empty one. *pafter gets the token after the ). */
static Token *pp_expand_call(const Macro *m, const Token *name, Token **pafter, Token **pclose) {
    Token *open = name->next;
    int nargs;
    Token **args = pp_read_args(m, name, open, &nargs, pafter, pclose);
    Token *head = NULL, **tail = &head;
    int pend = 0; /* the space before an empty parameter, kept for the next token */
    for (Token *t = m->body, *bt = NULL; t; bt = t, t = t->next) {
        if (t->kind == TK_PUNCT && t->len == 1 && t->loc[0] == '#') {
            Token *s = pp_stringize(args[param_index(m, t->next)], name);
            s->file = name->file;
            s->line = name->line;
            s->col = name->col;
            *tail = s;
            tail = &s->next;
            t = t->next; /* the parameter is consumed by the stringizing; the loop advances past it */
            continue;
        }
        if (t->kind == TK_PUNCT && t->len == 2 && !strncmp(t->loc, "##", 2)) {
            Token *c = tok_copy(t);
            c->file = name->file;
            c->line = name->line;
            c->col = name->col;
            c->splice = 1;
            *tail = c;
            tail = &c->next;
            continue;
        }
        int pi = param_index(m, t);
        if (pi >= 0) {
            int adj = (bt && bt->kind == TK_PUNCT && bt->len == 2 && !strncmp(bt->loc, "##", 2))
                || (t->next && t->next->kind == TK_PUNCT && t->next->len == 2
                    && !strncmp(t->next->loc, "##", 2));
            Token *out = adj ? pp_arg_copies(args[pi]) : pp_expand_arg(args[pi]);
            if (out) {
                /* the first token of the expansion takes the parameter's spacing.
                 * also when ## follows -- the space BEFORE the parameter is
                 * not what ## pastes (q < p0 ## x with p0 = bar keeps "< bar").
                 * or the space kept from an empty parameter in front of it */
                out->has_space = t->has_space || pend;
                pend = 0; /* the kept space is spent on this token */
                out->at_bol = t->at_bol;
                out->keep_space = t->keep_space; /* a marked head keeps its space */
                *tail = out;
                Token *last = out;
                while (last->next)
                    last = last->next;
                tail = &last->next;
            } else if (adj) {
                /* the empty argument next to ## is a placemarker;
                 * pasting with it leaves the other side unchanged. */
                Token *mk = xcalloc(1, sizeof *mk);
                mk->file = name->file;
                mk->line = name->line;
                mk->col = name->col;
                mk->marker = 1;
                *tail = mk;
                tail = &mk->next;
            } else {
                if (!head && t->next) {
                    /* an empty argument at the head of the body is
                     * dropped and the next body token slides into the head; the space it
                     * had in the body is its own (a (G() y) with G(p0) "p0 -" keeps " -"). */
                    t->next->keep_space = 1;
                }
                /* the space before an empty parameter survives
                 * anywhere in the body: it passes to the next body token, or, at the
                 * body's end, out of the expansion to the token after it */
                if (t->has_space || pend) {
                    if (t->next)
                        pend = 1;
                    else if (head) {
                        Token *l = head;
                        while (l->next)
                            l = l->next;
                        l->space_after = 1;
                        pend = 0;
                    }
                }
            }
            continue;
        }
        Token *c = tok_copy(t);
        if (pend) { /* the token after an empty parameter keeps the space */
            c->has_space = 1;
            pend = 0;
        }
        c->file = name->file;
        c->line = name->line;
        c->col = name->col;
        c->splice = 1; /* a ## of the body pastes in the rescan */
        *tail = c;
        tail = &c->next;
    }
        *tail = NULL;
    return head ? pp_paste_pass(head, name) : NULL;
}

/* A copy of m's object-like body, each token carrying the name token's hide set plus m, and
 * the name token's file and line (so __LINE__ in a body is the line of the use). NULL for an
 * empty body. */
static Token *pp_expand_object(const Macro *m, const Token *name) {
    if (!m->body)
        return NULL;
    HideSet *hs = hs_add(name->hideset, m->name);
    Token *head = NULL, **tail = &head;
    for (Token *t = m->body; t; t = t->next) {
        Token *c = tok_copy(t);
        c->hideset = hs;
        c->file = name->file;
        c->line = name->line;
        c->col = name->col;
        if (t->kind == TK_PUNCT && t->len == 2 && !strncmp(t->loc, "##", 2))
            c->splice = 1; /* a ## of the body pastes in the rescan */
        *tail = c;
        tail = &c->next;
    }
    return head;
}

/* The tokens of the rest of one file, from tok to its eof, after preprocessing: a new list
 * ending in a copy of the eof. */
/* a replacement list is spliced ahead of the walk (`tok = rep`) and consumed
    token by token, but it is never linked into the input chain, so free_tokens(in)
    never sees it. Record (head, tail) pairs and free them when the walk is done:
    the strings were taken by the output copies as they were made (see below). */
struct Grave { Token **toks; int n, cap; };

static void grave_add(struct Grave *g, Token *head, Token *tail) {
    int cnt = 0;
    for (Token *u = head; u; u = u->next) {
        cnt++;
        u->in_rep = 1; /* the walk must not drop these; the graves list frees them */
        if (u == tail)
            break;
    }
    if (g->n + cnt > g->cap) {
        g->cap = (g->n + cnt) * 2 + 32;
        Token **t = xmalloc((size_t)g->cap * sizeof *t);
        for (int i = 0; i < g->n; i++)
            t[i] = g->toks[i];
        free(g->toks);
        g->toks = t;
    }
    for (Token *u = head; u && cnt; u = u->next) {
        g->toks[g->n++] = u;
        cnt--;
    }
}

/* the input structs of the span [from..to) go back to the pool as the walk passes them,
 * so the input list shrinks while the output grows instead of both being whole at the peak.
 * Grave-owned tokens stay (the graves list frees them); the strings are left alone: they are
 * shared with the copies or die with the list. */
static void pp_drop_span(Token *from, Token *to)
{
    for (Token *u = from; u != to;) {
        Token *n = u->next;
        if (!u->in_rep)
            tok_drop(u);
        u = n;
    }
}

static Token *pp_tokens(Token *tok) {
    Token *head = NULL, **tail = &head;
    struct Grave graves = { NULL, 0, 0 }; /* consumed replacement lists */
    int carry = 0; /* has_space carried by an empty replacement to the next token */
    Token *last_out = NULL; /* the last token emitted to the output list */
    Token **last_link = &head; /* the link pointing to last_out */
    struct Cond *cond = NULL; /* the innermost open conditional group */
    for (;;) {
        if (tok->kind == TK_EOF) {
            if (cond)
                error_at(cond->start, "unterminated #if");
            *tail = tok_copy(tok);
            break;
        }
        if (tok->kind == TK_PUNCT && tok->at_bol && tok->len == 1 && tok->loc[0] == '%'
            && tok->next && tok->next->kind == TK_PUNCT && tok->next->len == 1 && tok->next->loc[0] == ':') {
            tok->loc = "#"; /* %: at the line's start is # (6.4.6); mid-line pairs
                             * are left, a pasted cat(%,:) needs them */
            tok->len = 1;
            tok->next = tok->next->next;
        }
        if (tok->kind == TK_PUNCT && tok->at_bol && tok->len == 1 && tok->loc[0] == '#'
            && !tok->from_macro) {
            Token *end = tok; /* the first at_bol token (or the eof) after the line */
            while (end->next && !(end->next->kind == TK_EOF || end->next->at_bol))
                end = end->next;
            end = end->next;
            Token *rep = pp_directive(tok, end, &cond);
            if (rep) {
                /* only #include returns tokens, and they were preprocessed
                 * inside pp_include with the macros defined up to the #include (6.10.3p10).
                 * They must not be rescanned here: a macro defined after the #include (in
                 * this file or in a header that included another) would apply to them, and
                 * a declaration in an included file would expand its own macro (zstd's huf.h and
                 * stb_image.h do this). Link them to the output as they are. */
                rep->has_space = tok->has_space;
                rep->at_bol = tok->at_bol;
                Token *last = rep;
                while (last->next)
                    last = last->next;
                *tail = rep; /* appended after the output so far (last_link holds the
                              * last token, not the append link) */
                last_link = tail;
                tail = &last->next;
                last_out = NULL; /* an include's tokens paste with nothing */
                pp_drop_span(tok, end); /* the directive line is consumed */
                tok = end;
            } else {
                if (tok->has_space)
                    carry = 1;
                pp_drop_span(tok, end); /* the directive line is consumed */
                tok = end;
            }
            continue;
        }
        if (tok->kind == TK_PUNCT && tok->len == 2 && !strncmp(tok->loc, "##", 2)
            && tok->splice && cond_active(cond)) {
            /* a ## that came from a macro body: it pastes with its neighbors */
            Token *r = tok->next;
            if (!last_out) {
                if (!tok->in_rep)
                    tok_drop(tok); /* the ## dies with no left side */
                tok = r; /* no left side: it copies as a plain token */
                continue;
            }
            if (r->kind == TK_EOF) {
                if (!tok->in_rep)
                    tok_drop(tok); /* the ## dies with no right side */
                tok = r; /* no right side: copy it */
                continue;
            }
            Token *p = pp_paste_two(last_out, r, tok);
            p->hideset = last_out->hideset;
            *last_link = p; /* the paste replaces both operands */
            p->next = *tail;
            tail = &p->next;
            last_out = p;
            Token *after = r->next; /* the operands are consumed */
            if (!r->in_rep)
                tok_drop(r);
            if (!tok->in_rep)
                tok_drop(tok); /* the ## itself */
            tok = after;
            continue;
        }
        /* a keyword is an identifier to the preprocessor; a #define of one expands (6.10.3) */
        if (tok->kind == TK_IDENT || tok->kind == TK_KEYWORD) {
            Macro *m = macro_get_n(tok->loc, tok->len);
            /* the predefined macros expand where they are met (a #define wins over it) */
            if (!m && !hs_has_n(tok->hideset, tok->loc, tok->len))
                m = pp_predef_macro(tok);
            /* 6.10.1p6 - in a skipped group nothing expands (zlib's
             * deflate.c: F() under a false #if, arity checked today) */
            if (m && cond_active(cond) && !hs_has_n(tok->hideset, tok->loc, tok->len)) {
                Token *rep;
                Token *after = tok->next; /* the token after the name */
                Token *close = NULL; /* the ) of a function-like call, if any */
                int called;
                if (m->function) {
                    called = tok->next->kind == TK_PUNCT && tok->next->len == 1
                        && tok->next->loc[0] == '('; /* C99: even if they are separated by whitespace */
                    rep = called ? pp_expand_call(m, tok, &after, &close) : NULL;
                } else {
                    called = 1;
                    rep = pp_expand_object(m, tok);
                }
                if (called) {
                if (rep) {
                    /* the new hide set of the replacement's tokens. it is the
                     * name's set intersected with the ) of the call (not the token after
                     * it, which is usually an unpainted source token and emptied the set,
                     * so ff(4) -> gg(4) -> ff(4) looped forever, mutual.c). */
                    HideSet *hs = m->function ? hs_add(hs_and(tok->hideset, close ? close->hideset : NULL), m->name)
                                              : hs_add(tok->hideset, m->name);
                    for (Token *c = rep; c; c = c->next) {
                        c->hideset = c->hideset ? hs_or(c->hideset, hs) : hs;
                        c->from_macro = 1;
                    }
                    if (!rep->keep_space) /* see pp_expand_call and b32cc.h */
                        rep->has_space = tok->has_space;
                    rep->keep_space = 0;
                    rep->at_bol = tok->at_bol;
                    Token *last = rep;
                    while (last->next)
                        last = last->next;
                    last_out = last;
                    grave_add(&graves, rep, last); /* before the tail is relinked */
                    last->next = after;
                    pp_drop_span(tok, after); /* the name (and the call) is consumed */
                    tok = rep;
                    continue;
                }
                if (tok->has_space)
                    carry = 1;
                last_out = NULL; /* an empty side of a following ## drops the ## */
                pp_drop_span(tok, after); /* the name (and the call) is dropped */
                tok = after; /* the empty replacement: the name (and the call) is dropped */
                continue;
                }
                /* a function-like name without the (: it is just a name, copied below */
            }
        }
        if (tok_name(tok, "_Pragma") && cond_active(cond) && if_op(tok->next, "(")
            && tok->next->next->kind == TK_STR && if_op(tok->next->next->next, ")")) {
            /* _Pragma ( string-literal ) is removed with its operands */
            if (tok->has_space)
                carry = 1;
            last_out = NULL;
            Token *after = tok->next->next->next->next;
            pp_drop_span(tok, after); /* the operator and its operands */
            tok = after;
            continue;
        }
        if (!cond_active(cond)) {
            Token *n = tok->next; /* a token of a skipped group: dropped unread */
            if (!tok->in_rep)
                tok_drop(tok);
            tok = n;
            continue;
        }
        if (tok->bad) /* an unterminated literal is an error only where it survives:
                         the skipped group above dropped its tokens unread */
            error_at(tok, "unterminated %s",
                     tok->kind == TK_STR ? "string" : "character constant");
        if (tok->badesc) /* an invalid escape, deferred the same way in lex.c */
            error_at(tok, "invalid escape");
        if (tok->badnum && !pp_prescanning) /* the same for a pp-number that
                            is no valid constant (10abc, 1.5abc, 1u8, 1.2.3, 0x1.8, 1e+, 08):
                            a paste or #x consumed its pieces, so they never get here, and
                            an argument's prescan keeps quiet until the output knows */
        {
            int k = 1, pnf = 0; /* a . or an exponent letter: aimed at a float */
            while (k < tok->len && tok->loc[k] >= '0' && tok->loc[k] <= '7')
                k++;
            if (k < tok->len && (tok->loc[k] == '8' || tok->loc[k] == '9'))
                error_at(tok, "invalid digit '%c' in octal constant", tok->loc[k]);
            else {
                for (; k < tok->len; k++)
                    if (strchr(".eEpP", tok->loc[k]))
                        pnf = 1;
                error_at(tok, "invalid %s", pnf ? "floating constant"
                                                : "suffix on integer constant");
            }
        }
        Token *c = tok_copy(tok);
        if (!tok->from_macro) { /* the copy takes the strings, the grave keeps structs only */
            c->str = tok->str;
            c->wstr = tok->wstr;
            tok->str = NULL;
            tok->wstr = NULL;
        }
        c->hideset = tok->hideset; /* a hidden name stays hidden */
        if (carry) {
            c->has_space = 1;
            carry = 0;
        }
        if (tok->space_after) /* an empty parameter's space left the expansion:
                                 the token after it keeps a space */
            carry = 1;
        *tail = c;
        last_link = tail;
        tail = &c->next;
        last_out = c;
        Token *after = tok->next;
        if (!tok->in_rep)
            tok_drop(tok); /* the copy replaces it; the pool recycles the struct */
        tok = after;
    }
    for (int i = 0; i < graves.n; i++) /* one by one; the tail's next was relinked */
        free_tok1(graves.toks[i]);
    free(graves.toks);
    /* the input structs went back to the pool as the walk passed them (the output is
     * all copies); only the input EOF is left, and the copy above is the list's EOF. */
    if (!tok->in_rep)
        tok_drop(tok);
    return head;
}

/* The -D NAME[=VALUE]s of the command line (dirs above), set once before the first
 * preprocess. */
static char **defines;
static int n_defines;

/* a new translation unit: the file's own macros (the -D's are re-added by
 * preprocess) and its own #line state. */
void pp_reset(void) {
    /* the table dies with the translation unit, so free it instead of
     * abandoning it. The bodies are the macro table's alone: expansions are
     * tok_copy's, and their str's are freed here, not by free_tokens. */
    for (Macro *m = macros; m;) {
        Macro *n = m->next;
        for (Token *t = m->body; t;) {
            Token *u = t->next;
            free(t->str);
            free((char *)t->wstr);
            free(t);
            t = u;
        }
        for (int i = 0; i < m->nparams; i++)
            free(m->params[i]);
        free(m->params);
        free(m->name);
        free(m);
        m = n;
    }
    macros = NULL;
    free(mtab); /* the hash dies with the macros */
    mtab = NULL, mtsz = mtn = 0;
    pp_lineoff = 0;
    pp_fileover = NULL;
}

void pp_set_options(char **d, int nd, char **df, int ndf) {
    dirs = d;
    n_dirs = nd;
    defines = df;
    n_defines = ndf;
}

/* A -D NAME[=VALUE]: #define NAME 1 or #define NAME VALUE, before the file's first line. */
static void pp_define_line(const char *d) {
    const char *eq = strchr(d, '=');
    size_t nlen = eq ? (size_t)(eq - d) : strlen(d);
    const char *val = eq ? eq + 1 : "1";
    Macro *m = xcalloc(1, sizeof *m);
    m->name = xstrndup(d, nlen);
    if (*val) {
        Token *t = lex("-D", val);
        Token **bt = &m->body;
        for (; t->kind != TK_EOF; t = t->next) {
            *bt = tok_copy(t);
            bt = &(*bt)->next;
        }
    }
    macro_add(m);
}

Token *preprocess(Token *tok) {
    (void)dirs;
    (void)n_dirs;
    for (int i = 0; i < n_defines; i++)
        pp_define_line(defines[i]);
    Token *out = pp_tokens(tok);
    pp_digraphs(out); /* the last spelling of the unit: <: [ and so on (6.4.6) */
    return out;
}
