/* b32ld: the linker. The layout puts the text sections of all the inputs first, then the
   rodata, the data and the bss, each in input order; bss is written as zeros. A global name
   defined twice is an error, and so is a name that a relocation needs and nothing defines.
   With --gc-sections, the sections that the first text section does not reach are left out. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "link.h"

#define BUCKETS 4096


/* One input of the link: an object that is laid out, with the address of each section and
   which sections are kept (1) or left out (0). */
typedef struct {
    const char *path;
    Object obj;
    unsigned long *starts;
    unsigned char *keep;
} Input;

/* A name that some input refers to without defining it: a name that a member of an archive
   must define to be taken. */
typedef struct Ref {
    const char *name;
    struct Ref *next;
} Ref;

/* A global symbol: the input that defines it and its section and value there (input -1 for
   the linker's own symbols, whose value is their address). addr is its address in the image,
   set once the layout is known. */
typedef struct Global {
    const char *name;
    const char *path;
    long input;
    unsigned long section;
    unsigned long value;
    unsigned long addr;
    struct Global *next;
} Global;

/* The relocations of one input, grouped by section: those of section j are
   order[first[j]] up to order[first[j + 1]]. */
typedef struct {
    unsigned long *first;
    unsigned long *order;
} RelIndex;

/* A section, named by its input and its index in that input. */
typedef struct {
    unsigned long input;
    unsigned long section;
} SecRef;

static Global *table[BUCKETS];
static Ref *refs[BUCKETS];

/* A hash of a name (djb2). */
static unsigned long hash(const char *s) {
    unsigned long h = 5381;
    while (*s) {
        h = h * 33 + (unsigned char)*s++;
    }
    return h;
}

/* The global with this name, or NULL. */
static Global *find_global(const char *name) {
    Global *g;
    for (g = table[hash(name) % BUCKETS]; g; g = g->next) {
        if (strcmp(g->name, name) == 0) {
            return g;
        }
    }
    return NULL;
}

/* Enter a global name in the table and return it. */
static Global *add_global(const char *name, const char *path, long input, unsigned long section,
                          unsigned long value) {
    Global *g = malloc(sizeof *g);
    unsigned long b = hash(name) % BUCKETS;
    g->name = name;
    g->path = path;
    g->input = input;
    g->section = section;
    g->value = value;
    g->addr = 0;
    g->next = table[b];
    table[b] = g;
    return g;
}

/* Enter the name as one that an input refers to. */
static void add_ref(const char *name) {
    Ref *r;
    unsigned long b = hash(name) % BUCKETS;
    for (r = refs[b]; r; r = r->next) {
        if (strcmp(r->name, name) == 0) {
            return;
        }
    }
    r = malloc(sizeof *r);
    r->name = name;
    r->next = refs[b];
    refs[b] = r;
}

/* Whether some input refers to the name. */
static int has_ref(const char *name) {
    Ref *r;
    for (r = refs[hash(name) % BUCKETS]; r; r = r->next) {
        if (strcmp(r->name, name) == 0) {
            return 1;
        }
    }
    return 0;
}

/* Enter the globals of input number index, and the names it refers to. A name defined twice is
   an error. */
static int define_input(const Input *in, long index, char *err, unsigned long errlen) {
    unsigned long j;
    for (j = 0; j < in->obj.nsymbols; j++) {
        const ObjSymbol *s = &in->obj.symbols[j];
        Global *g;
        if (s->section == OBJ_UNDEF) {
            add_ref(s->name);
            continue;
        }
        if (!s->global) {
            continue;
        }
        g = find_global(s->name);
        if (g) {
            snprintf(err, errlen, "multiple definition of %s (in %s, first defined in %s)",
                     s->name, in->path, g->path);
            return 1;
        }
        add_global(s->name, in->path, index, s->section, s->value);
    }
    return 0;
}

/* Whether an object defines a global that some input refers to and nothing defines yet. */
static int defines_wanted(const Object *o) {
    unsigned long j;
    for (j = 0; j < o->nsymbols; j++) {
        const ObjSymbol *s = &o->symbols[j];
        if (s->global && s->section != OBJ_UNDEF && has_ref(s->name) && !find_global(s->name)) {
            return 1;
        }
    }
    return 0;
}

/* Add a member to the inputs, as the next one of the link. */
static int enter(const Member *m, Input *fin, int *nf, char *err, unsigned long errlen) {
    Input *in = &fin[*nf];
    in->path = m->path;
    in->obj = m->obj;
    in->starts = NULL;
    in->keep = NULL;
    (*nf)++;
    return define_input(in, *nf - 1, err, errlen);
}

/* Choose the inputs in command-line order. An object is always taken. For an archive, the
   linker goes through its members in order and takes each one that defines a name that is
   wanted, and repeats the pass until a pass takes nothing. Members of one archive are contiguous
   in all (group > 0). */
static int select_inputs(Member *all, int n, Input *fin, int *nf, char *err, unsigned long errlen) {
    int i = 0;
    while (i < n) {
        int j = i, k, changed;
        char *taken;
        if (all[i].group == 0) {
            if (enter(&all[i], fin, nf, err, errlen)) {
                return 1;
            }
            i++;
            continue;
        }
        while (j < n && all[j].group == all[i].group) {
            j++;
        }
        taken = calloc(j - i + 1, 1);
        do {
            changed = 0;
            for (k = i; k < j; k++) {
                if (!taken[k - i] && defines_wanted(&all[k].obj)) {
                    taken[k - i] = 1;
                    changed = 1;
                    if (enter(&all[k], fin, nf, err, errlen)) {
                        free(taken);
                        return 1;
                    }
                }
            }
        } while (changed);
        free(taken);
        i = j;
    }
    return 0;
}

/* Enter the linker's own symbols: the first bss word, the end of bss and the
   end of the image. An input that defines one of them is an error. */
static int define_linker_symbols(unsigned long bss_start, unsigned long end, char *err,
                                 unsigned long errlen) {
    static const char *names[] = {"__bss_start", "__bss_end", "__end"};
    unsigned long addrs[3];
    int i;
    addrs[0] = bss_start;
    addrs[1] = end;
    addrs[2] = end;
    for (i = 0; i < 3; i++) {
        Global *g = find_global(names[i]);
        if (g) {
            snprintf(err, errlen, "multiple definition of %s (in the linker, first defined in %s)",
                     names[i], g->path);
            return 1;
        }
        add_global(names[i], "the linker", -1, 0, addrs[i])->addr = addrs[i];
    }
    return 0;
}

/* Give every global its address in the image, now that the layout is known. */
static void set_addresses(const Input *in) {
    unsigned long b;
    for (b = 0; b < BUCKETS; b++) {
        Global *g;
        for (g = table[b]; g; g = g->next) {
            if (g->input >= 0) {
                g->addr = in[g->input].starts[g->section] + g->value;
            }
        }
    }
}

/* Give every kept section its address: text, rodata, data, bss, each kind in input order.
   bss_start is the address of the first bss word, end the word after the image. */
static void layout(Input *in, int n, unsigned long base, unsigned long *bss_start,
                   unsigned long *end) {
    unsigned long addr = base;
    int kind, i;
    *bss_start = base;
    for (i = 0; i < n; i++) {
        in[i].starts = calloc(in[i].obj.nsections + 1, sizeof *in[i].starts);
    }
    for (kind = SEC_TEXT; kind <= SEC_BSS; kind++) {
        if (kind == SEC_BSS) {
            *bss_start = addr;
        }
        for (i = 0; i < n; i++) {
            unsigned long j;
            for (j = 0; j < in[i].obj.nsections; j++) {
                if (in[i].obj.sections[j].kind == kind && in[i].keep[j]) {
                    in[i].starts[j] = addr;
                    addr += in[i].obj.sections[j].size;
                }
            }
        }
    }
    *end = addr;
}

/* The address of symbol sym of input i: its own definition, or else the global one.
   Returns 0 when nothing defines it. */
static int symbol_address(const Input *in, unsigned long sym, unsigned long *addr) {
    const ObjSymbol *s = &in->obj.symbols[sym];
    Global *g;
    if (s->section != OBJ_UNDEF) {
        *addr = in->starts[s->section] + s->value;
        return 1;
    }
    g = find_global(s->name);
    if (!g) {
        return 0;
    }
    *addr = g->addr;
    return 1;
}

/* Put a relocation's value into its word w, in the field of its kind. pc is the address of
   the word. Returns NULL, or the message of the check that failed. */
static const char *patch(unsigned long *w, int kind, long long value, long long pc) {
    long long d = value - pc;
    switch (kind) {
    case RELOC_ABS32:
        *w = (unsigned long)value & 0xFFFFFFFFUL;
        return NULL;
    case RELOC_LO16:
        *w |= ((unsigned long)value & 0xFFFFUL) << 8;
        return NULL;
    case RELOC_HI16:
        *w |= (((unsigned long)value >> 16) & 0xFFFFUL) << 8;
        return NULL;
    case RELOC_ABS16:
        if (value < 0 || value > 0xFFFFLL) {
            return "a value does not fit in 16 bits";
        }
        *w |= ((unsigned long)value & 0xFFFFUL) << 8;
        return NULL;
    case RELOC_BRANCH16:
        if (d & 3) {
            return "an offset is not a multiple of 4";
        }
        if (d < -(1LL << 15) || d >= (1LL << 15)) {
            return "a branch does not reach its label";
        }
        *w |= ((unsigned long)d & 0xFFFFUL) << 12;
        return NULL;
    case RELOC_JUMP27:
        if (d & 3) {
            return "an offset is not a multiple of 4";
        }
        if (d < -(1LL << 26) || d >= (1LL << 26)) {
            return "a jump does not reach its label";
        }
        *w |= ((unsigned long)d & 0x7FFFFFFUL) << 1;
        return NULL;
    default:
        if (d < -(1LL << 15) || d >= (1LL << 15)) {
            return "a savpc offset does not fit in 16 bits";
        }
        *w |= ((unsigned long)d & 0xFFFFUL) << 12;
        return NULL;
    }
}

/* Copy every kept input section's contents into the image, at their addresses. */
static void copy_contents(const Input *in, int n, unsigned long base, unsigned long *words) {
    int i;
    for (i = 0; i < n; i++) {
        unsigned long j;
        for (j = 0; j < in[i].obj.nsections; j++) {
            const ObjSection *s = &in[i].obj.sections[j];
            unsigned long k;
            if (s->kind == SEC_BSS || !in[i].keep[j]) {
                continue;
            }
            for (k = 0; k < s->size / 4; k++) {
                words[(in[i].starts[j] - base) / 4 + k] = s->words[k];
            }
        }
    }
}

/* Apply the relocations of every kept section of every input to the image. */
static int apply_relocs(Input *in, int n, unsigned long base, unsigned long *words,
                        char *err, unsigned long errlen) {
    int i;
    for (i = 0; i < n; i++) {
        unsigned long k;
        for (k = 0; k < in[i].obj.nrelocs; k++) {
            const ObjReloc *r = &in[i].obj.relocs[k];
            unsigned long target, pc, *w;
            const char *msg;
            if (!in[i].keep[r->section]) {
                continue;
            }
            if (!symbol_address(&in[i], r->symbol, &target)) {
                snprintf(err, errlen, "undefined %s (used in %s)",
                         in[i].obj.symbols[r->symbol].name, in[i].path);
                return 1;
            }
            pc = in[i].starts[r->section] + r->offset;
            w = &words[(pc - base) / 4];
            msg = patch(w, r->kind, (long long)target + r->addend, (long long)pc);
            if (msg && r->kind == RELOC_ABS16) {
                snprintf(err, errlen, "%s: %s: %s", in[i].path,
                         in[i].obj.symbols[r->symbol].name, msg);
                return 1;
            }
            if (msg) {
                snprintf(err, errlen, "%s: %s", in[i].path, msg);
                return 1;
            }
        }
    }
    return 0;
}

/* Group the relocations of an object by the section they are in. */
static RelIndex index_relocs(const Object *o) {
    RelIndex x;
    unsigned long k, j;
    unsigned long *pos = malloc((o->nsections + 1) * sizeof *pos);
    x.first = calloc(o->nsections + 1, sizeof *x.first);
    x.order = malloc((o->nrelocs + 1) * sizeof *x.order);
    for (k = 0; k < o->nrelocs; k++) {
        x.first[o->relocs[k].section + 1]++;
    }
    for (j = 0; j < o->nsections; j++) {
        x.first[j + 1] += x.first[j];
    }
    memcpy(pos, x.first, (o->nsections + 1) * sizeof *pos);
    for (k = 0; k < o->nrelocs; k++) {
        x.order[pos[o->relocs[k].section]++] = k;
    }
    free(pos);
    return x;
}

/* Keep a section that is not kept yet, and push it on the work stack. */
static void keep_section(Input *in, SecRef r, SecRef *stack, unsigned long *top) {
    if (!in[r.input].keep[r.section]) {
        in[r.input].keep[r.section] = 1;
        stack[(*top)++] = r;
    }
}

/* --gc-sections: keep the first text section of the first input, and every section that a kept
   section refers to through a relocation, transitively. A stack holds the kept sections whose
   relocations are not followed yet, so each section is pushed once. */
static void gc_mark(Input *in, int n) {
    unsigned long total = 0, top = 0, i, j;
    SecRef *stack;
    RelIndex *idx = calloc(n + 1, sizeof *idx);
    for (i = 0; i < (unsigned long)n; i++) {
        total += in[i].obj.nsections;
        idx[i] = index_relocs(&in[i].obj);
    }
    stack = malloc((total + 1) * sizeof *stack);
    if (n > 0) {
        for (j = 0; j < in[0].obj.nsections; j++) {
            if (in[0].obj.sections[j].kind == SEC_TEXT) {
                SecRef root = {0, j};
                keep_section(in, root, stack, &top);
                break;
            }
        }
    }
    while (top > 0) {
        SecRef s = stack[--top];
        const Object *o = &in[s.input].obj;
        unsigned long k;
        for (k = idx[s.input].first[s.section]; k < idx[s.input].first[s.section + 1]; k++) {
            const ObjReloc *r = &o->relocs[idx[s.input].order[k]];
            const ObjSymbol *sym = &o->symbols[r->symbol];
            SecRef target;
            Global *g;
            if (sym->section != OBJ_UNDEF) {
                target.input = s.input;
                target.section = sym->section;
                keep_section(in, target, stack, &top);
                continue;
            }
            g = find_global(sym->name);
            if (g && g->input >= 0) {
                target.input = (unsigned long)g->input;
                target.section = g->section;
                keep_section(in, target, stack, &top);
            }
        }
    }
    for (i = 0; i < (unsigned long)n; i++) {
        free(idx[i].first);
        free(idx[i].order);
    }
    free(idx);
    free(stack);
}

/* Free the global table, the names that are referred to, and the addresses and kept flags of
   the sections. */
static void release(Input *in, int n) {
    int b, i;
    for (b = 0; b < BUCKETS; b++) {
        Global *g = table[b];
        Ref *r = refs[b];
        while (g) {
            Global *next = g->next;
            free(g);
            g = next;
        }
        table[b] = NULL;
        while (r) {
            Ref *next = r->next;
            free(r);
            r = next;
        }
        refs[b] = NULL;
    }
    for (i = 0; i < n; i++) {
        free(in[i].starts);
        in[i].starts = NULL;
        free(in[i].keep);
        in[i].keep = NULL;
    }
}

/* One line of the map: a section (rank 0; u1 is its place in the layout) or a symbol (rank 1;
   u1 is its input and u2 its index in the file). kind is 's', 'g' or 'l'. */
typedef struct {
    unsigned long addr, size, u1, u2;
    int rank;
    int sec_kind;   /* a section line: its kind (SEC_*), named by map_kind_names */
    char kind;
    const char *name;
    const char *path;
} MapEntry;

/* The kinds of a section as the map gives them (the last field of a section line). */
static const char *const map_kind_names[] = {"text", "rodata", "data", "bss"};

/* The order of the map: by address, a section before the symbols at its address, then by place
   (layout, or input and then symbol index). */
static int map_cmp(const void *pa, const void *pb) {
    const MapEntry *a = pa, *b = pb;
    if (a->addr != b->addr) {
        return a->addr < b->addr ? -1 : 1;
    }
    if (a->rank != b->rank) {
        return a->rank - b->rank;
    }
    if (a->u1 != b->u1) {
        return a->u1 < b->u1 ? -1 : 1;
    }
    if (a->u2 != b->u2) {
        return a->u2 < b->u2 ? -1 : 1;
    }
    return 0;
}

/* The map of the image (--map): one line per kept section and per symbol defined in a kept
   section, sorted by address. Returns the text (malloc'd, with its end as '\0'). */
static char *build_map(const Input *in, int n) {
    unsigned long total = 0, k = 0, seq = 0, i, j, len = 0;
    MapEntry *e;
    char *text, *at;
    int kind;
    for (i = 0; i < (unsigned long)n; i++) {
        total += in[i].obj.nsections + in[i].obj.nsymbols;
    }
    e = malloc((total + 1) * sizeof *e);
    for (kind = SEC_TEXT; kind <= SEC_BSS; kind++) {
        for (i = 0; i < (unsigned long)n; i++) {
            for (j = 0; j < in[i].obj.nsections; j++) {
                const ObjSection *s = &in[i].obj.sections[j];
                if (s->kind == kind && in[i].keep[j]) {
                    MapEntry *m = &e[k++];
                    m->addr = in[i].starts[j];
                    m->size = s->size;
                    m->u1 = seq++;
                    m->u2 = 0;
                    m->rank = 0;
                    m->sec_kind = kind;
                    m->kind = 's';
                    m->name = s->name;
                    m->path = in[i].path;
                }
            }
        }
    }
    for (i = 0; i < (unsigned long)n; i++) {
        for (j = 0; j < in[i].obj.nsymbols; j++) {
            const ObjSymbol *s = &in[i].obj.symbols[j];
            MapEntry *m;
            if (s->section == OBJ_UNDEF || !in[i].keep[s->section]) {
                continue;
            }
            m = &e[k++];
            m->addr = in[i].starts[s->section] + s->value;
            m->size = 0;
            m->u1 = i;
            m->u2 = j;
            m->rank = 1;
            m->sec_kind = 0;
            m->kind = s->global ? 'g' : 'l';
            m->name = s->name;
            m->path = in[i].path;
        }
    }
    qsort(e, k, sizeof *e, map_cmp);
    for (i = 0; i < k; i++) {
        len += strlen(e[i].name) + strlen(e[i].path) + 64;
    }
    text = malloc(len + 1);
    at = text;
    for (i = 0; i < k; i++) {
        const MapEntry *m = &e[i];
        if (m->kind == 's') {
            at += sprintf(at, "%08lx s %s %s %lu %s\n", m->addr, m->name, m->path, m->size,
                          map_kind_names[m->sec_kind]);
        } else {
            at += sprintf(at, "%08lx %c %s %s\n", m->addr, m->kind, m->name, m->path);
        }
    }
    *at = '\0';
    free(e);
    return text;
}

/* Link the members (all, in command-line order) into an image at base: the inputs chosen, the
   sections to keep (all, or by --gc-sections), the layout, the linker's symbols, the image and
   the relocations. */
int link_inputs(Member *all, int n, unsigned long base, int gc, int want_map, unsigned long **words,
                unsigned long *count, char **map, char *err, unsigned long errlen) {
    unsigned long end, bss_start, *img = NULL;
    Input *fin;
    int i, nf = 0, failed;
    *map = NULL;
    if (base % 4) {
        snprintf(err, errlen, "the base is not a multiple of 4");
        return 1;
    }
    fin = calloc(n + 1, sizeof *fin);
    failed = select_inputs(all, n, fin, &nf, err, errlen);
    for (i = 0; i < nf; i++) {
        fin[i].keep = calloc(fin[i].obj.nsections + 1, 1);
    }
    if (!failed && gc && nf > 0) {
        /* The program starts at the first text section of the first object: without one,
           the image would be empty. */
        unsigned long j;
        int has_text = 0;
        for (j = 0; j < fin[0].obj.nsections; j++) {
            has_text = has_text || fin[0].obj.sections[j].kind == SEC_TEXT;
        }
        if (!has_text) {
            snprintf(err, errlen,
                     "%s: has no text section, so --gc-sections has no start (the program starts in the first object)",
                     fin[0].path);
            failed = 1;
        }
    }
    if (!failed) {
        if (gc) {
            gc_mark(fin, nf);
        } else {
            for (i = 0; i < nf; i++) {
                memset(fin[i].keep, 1, fin[i].obj.nsections);
            }
        }
        layout(fin, nf, base, &bss_start, &end);
        if (end - base > IMAGE_LIMIT) {
            snprintf(err, errlen, "the image is %lu bytes, more than the 64 MiB of SDRAM", end - base);
            failed = 1;
        } else {
            set_addresses(fin);
            failed = define_linker_symbols(bss_start, end, err, errlen);
        }
    }
    if (!failed) {
        img = calloc((end - base) / 4 + 1, sizeof *img);
        if (img == NULL) {
            snprintf(err, errlen, "out of memory for the image");
            failed = 1;
        } else {
            copy_contents(fin, nf, base, img);
            failed = apply_relocs(fin, nf, base, img, err, errlen);
        }
    }
    if (!failed && want_map) {
        *map = build_map(fin, nf);
    }
    release(fin, nf);
    free(fin);
    if (failed) {
        free(img);
        return 1;
    }
    *words = img;
    *count = (end - base) / 4;
    return 0;
}
