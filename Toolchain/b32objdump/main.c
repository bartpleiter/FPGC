/* b32objdump: the disassembler, the reverse of b32as. It reads an object (b32as -c) or
   a linked image with its map (b32ld --map) and prints the code in b32as's syntax; --trace
   reads the retire trace of b32emu or b32sim. decode.c decodes the words; b32as/obj.c reads
   objects. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "decode.h"
#include "../b32as/obj.h"

static const char usage[] =
    "usage: b32objdump [-d] [-t] [-h] [-r] [--asm] [--base ADDR] [--map FILE] FILE\n"
    "       b32objdump --trace FILE [--map FILE]\n";
static const char *kind_names[] = {"text", "rodata", "data", "bss"};
static const char *reloc_names[] = {"", "ABS32", "LO16", "HI16", "BRANCH16", "JUMP27",
                                    "SAVPC16", "ABS16"};

/* A name at an address: a label of an object's section, or a symbol of the map. */
typedef struct {
    unsigned long addr;
    const char *name;
    int global;
} Label;

/* A section of a map: its address, size and kind (an index of kind_names, or -1 for a kind
   the map does not name). */
typedef struct {
    unsigned long addr, size;
    int kind;
} MapSec;

/* The labels, sorted by address (globals first among equal ones); the object and its section
   being dumped (NULL for an image); --asm, which prints only what b32as reads back; and the
   sections of the map, in address order (none when the map has no kinds). */
typedef struct {
    int asm_mode;
    Label *labels;
    size_t nlabels;
    MapSec *secs;
    size_t nsecs;
    const Object *obj;
    unsigned long sec;
} Ctx;

static void die(const char *msg, const char *what) {
    fprintf(stderr, "b32objdump: %s%s\n", msg, what);
    exit(1);
}

static void *xalloc(size_t n) {
    void *p = malloc(n ? n : 1);
    if (!p) {
        die("out of memory", "");
    }
    return p;
}

static void add_label(Ctx *c, unsigned long addr, const char *name, int global) {
    c->labels = realloc(c->labels, (c->nlabels + 1) * sizeof c->labels[0]);
    if (!c->labels) {
        die("out of memory", "");
    }
    c->labels[c->nlabels].addr = addr;
    c->labels[c->nlabels].name = name;
    c->labels[c->nlabels].global = global;
    c->nlabels++;
}

static int by_addr(const void *a, const void *b) {
    const Label *x = a, *y = b;
    if (x->addr != y->addr) {
        return x->addr < y->addr ? -1 : 1;
    }
    return y->global - x->global;
}

/* The label that addr is in: the last one at or below addr (the first of those at its
   address). *off is the distance from it. NULL when there is none. */
static const Label *label_at(const Ctx *c, unsigned long addr, unsigned long *off) {
    size_t lo = 0, hi = c->nlabels;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        if (c->labels[mid].addr <= addr) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    if (lo == 0) {
        return NULL;
    }
    lo--;
    while (lo > 0 && c->labels[lo - 1].addr == c->labels[lo].addr) {
        lo--;
    }
    *off = addr - c->labels[lo].addr;
    return &c->labels[lo];
}

/* "name" or "name+off" for the label that addr is in (written to buf), or NULL. */
static const char *name_for(const Ctx *c, unsigned long addr, char *buf, size_t size) {
    unsigned long off;
    const Label *l = label_at(c, addr, &off);
    if (!l) {
        return NULL;
    }
    if (off) {
        snprintf(buf, size, "%s+%lu", l->name, off);
    } else {
        snprintf(buf, size, "%s", l->name);
    }
    return buf;
}

/* A map (b32ld --map): its g and l lines are the labels; its first section gives the base of
   the image, unless --base was given; a section line with its kind (its last field) is a
   section of c->secs. */
static void load_map(Ctx *c, const char *path, unsigned long *base, int *have_base) {
    FILE *f = fopen(path, "r");
    char line[1024], name[512], kind, kname[16];
    unsigned long addr, size;
    if (!f) {
        die("cannot read ", path);
    }
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "%lx %c %511s", &addr, &kind, name) != 3) {
            continue;
        }
        if (kind == 's' && !*have_base) {
            *base = addr;
            *have_base = 1;
        } else if (kind == 'g' || kind == 'l') {
            char *copy = xalloc(strlen(name) + 1);
            strcpy(copy, name);
            add_label(c, addr, copy, kind == 'g');
        }
        if (kind == 's' && sscanf(line, "%*x %*c %*s %*s %lu %15s", &size, kname) == 2) {
            size_t k;
            c->secs = realloc(c->secs, (c->nsecs + 1) * sizeof c->secs[0]);
            if (!c->secs) {
                die("out of memory", "");
            }
            c->secs[c->nsecs].addr = addr;
            c->secs[c->nsecs].size = size;
            c->secs[c->nsecs].kind = -1;
            for (k = 0; k < 4; k++) {
                if (strcmp(kname, kind_names[k]) == 0) {
                    c->secs[c->nsecs].kind = (int)k;
                }
            }
            c->nsecs++;
        }
    }
    fclose(f);
    qsort(c->labels, c->nlabels, sizeof c->labels[0], by_addr);
}

/* The relocation of the word at offset off of section s, or NULL. */
static const ObjReloc *reloc_at(const Object *o, unsigned long s, unsigned long off) {
    unsigned long i;
    for (i = 0; i < o->nrelocs; i++) {
        if (o->relocs[i].section == s && o->relocs[i].offset == off) {
            return &o->relocs[i];
        }
    }
    return NULL;
}

/* The label that a branch or a relative jump at addr goes to (written to buf), or NULL: the
   constant is printed then. --asm always prints the constant, as b32as reads a label only
   where it is defined. */
static const char *target_named(const Ctx *c, unsigned long addr, const Insn *in, char *buf,
                                size_t size) {
    if (c->asm_mode || !(in->form == F_BRANCH || (in->form == F_JUMP && in->rel))) {
        return NULL;
    }
    return name_for(c, addr + in->imm, buf, size);
}

/* Prints an instruction, without a newline. named replaces the constant of the form (a label
   or a relocation's symbol); NULL prints the number. */
static void print_insn(const Insn *in, const char *named) {
    char num[32];
    const char *k;
    snprintf(num, sizeof num, "%ld", in->imm);
    k = named ? named : num;
    switch (in->form) {
    case F_BARE: printf("%s", in->mnem); break;
    case F_RRR: printf("%s r%d r%d r%d", in->mnem, in->a, in->b, in->c); break;
    case F_NOT: printf("not r%d r%d", in->a, in->c); break;
    case F_RIR: printf("%s r%d %s r%d", in->mnem, in->a, k, in->c); break;
    case F_LOAD: printf("%s %s r%d", in->mnem, k, in->c); break;
    case F_READ:
    case F_WRITE: printf("%s %s r%d r%d", in->mnem, k, in->a, in->c); break;
    case F_BRANCH: printf("%s r%d r%d %s", in->mnem, in->a, in->b, k); break;
    case F_JUMP: printf("%s %s", (named || !in->rel) ? "jump" : "jumpo", k); break;
    case F_JUMPR: printf("%s %s r%d", in->mnem, k, in->b); break;
    case F_SAVPC: printf("savpc %s r%d", k, in->c); break;
    case F_REG: printf("%s r%d", in->mnem, in->a); break;
    default: break;
    }
}

/* Prints n words at base: a line each, with the address and the word (-d), or only the
   instructions (--asm). code 0 is data: every word is .word. Labels print above their address,
   and a relocated word shows its symbol. */
static void dump_words(const Ctx *c, unsigned long base, const unsigned long *words,
                       unsigned long n, int code) {
    size_t li = 0;
    unsigned long i;
    char buf[300], target[300];
    const char *dw = c->asm_mode ? ".dw" : ".word";
    for (i = 0; i < n; i++) {
        unsigned long addr = base + 4 * i, w = words[i];
        const ObjReloc *r = c->obj ? reloc_at(c->obj, c->sec, 4 * i) : NULL;
        const char *named = NULL;
        Insn in = {0};
        int ok = code && decode(w, &in);
        while (li < c->nlabels && c->labels[li].addr <= addr) {
            if (c->labels[li].addr == addr && !c->asm_mode) {
                printf("%s:\n", c->labels[li].name);
            }
            li++;
        }
        if (r && !c->asm_mode) {
            const ObjSymbol *y = &c->obj->symbols[r->symbol];
            if (r->addend) {
                snprintf(buf, sizeof buf, "%s%+lld", y->name, r->addend);
            } else {
                snprintf(buf, sizeof buf, "%s", y->name);
            }
            named = buf;
        } else if (ok) {
            named = target_named(c, addr, &in, target, sizeof target);
        }
        if (!c->asm_mode) {
            printf("%08lx %08lx  ", addr, w);
        }
        if (ok) {
            print_insn(&in, named);
        } else if (named) {
            printf("%s %s", dw, named);
        } else {
            printf("%s 0x%08lx", dw, w);
            if (code && !c->asm_mode) {
                printf("  ; not an instruction");
            }
        }
        if (r && !c->asm_mode) {
            printf("  ; reloc %s", reloc_names[r->kind]);
        }
        putchar('\n');
    }
}

/* -d on an image with a map that has kinds: the words of each section by its kind (text as
   instructions; rodata, data and words that no section covers as .word; bss as one line with
   its size: the image holds bss as zero words, which are skipped). The sections are in address
   order. */
static void dump_image(Ctx *c, unsigned long base, const unsigned long *words, unsigned long n) {
    unsigned long pos = 0, s;
    for (s = 0; s < c->nsecs; s++) {
        const MapSec *m = &c->secs[s];
        unsigned long lo = m->addr > base ? (m->addr - base) / 4 : 0;
        unsigned long hi = m->addr + m->size > base ? (m->addr + m->size - base + 3) / 4 : 0;
        if (lo < pos) {
            lo = pos;
        }
        if (hi > n) {
            hi = n;
        }
        if (lo > hi) {
            lo = hi;
        }
        if (lo > pos) {
            dump_words(c, base + 4 * pos, words + pos, lo - pos, 0);
        }
        if (m->kind == SEC_BSS) {
            size_t li;
            if (!c->asm_mode) {
                for (li = 0; li < c->nlabels; li++) {
                    if (c->labels[li].addr == m->addr) {
                        printf("%s:\n", c->labels[li].name);
                    }
                }
                printf("%08lx  .zero %lu bytes, no contents\n", m->addr, m->size);
            }
        } else if (hi > lo) {
            dump_words(c, base + 4 * lo, words + lo, hi - lo, m->kind == SEC_TEXT);
        }
        if (hi > pos) {
            pos = hi;
        }
    }
    if (pos < n) {
        dump_words(c, base + 4 * pos, words + pos, n - pos, 0);
    }
}

/* -d on an object: each section; code as instructions, the others as words, bss as a count. */
static void dump_object(Ctx *c, const Object *o) {
    unsigned long s, i;
    for (s = 0; s < o->nsections; s++) {
        const ObjSection *sec = &o->sections[s];
        unsigned long n = sec->size / 4;
        if (c->asm_mode && sec->kind != SEC_TEXT) {
            continue;
        }
        if (!c->asm_mode) {
            printf("%sDisassembly of section %s (%s):\n", s ? "\n" : "", sec->name,
                   kind_names[sec->kind]);
        }
        c->obj = o;
        c->sec = s;
        c->nlabels = 0;
        for (i = 0; i < o->nsymbols; i++) {
            if (o->symbols[i].section == s) {
                add_label(c, o->symbols[i].value, o->symbols[i].name, o->symbols[i].global);
            }
        }
        if (c->nlabels > 1) {
            qsort(c->labels, c->nlabels, sizeof c->labels[0], by_addr);
        }
        if (sec->kind == SEC_BSS) {
            if (!c->asm_mode) {
                printf("        .zero %lu words, no contents\n", n);
            }
        } else {
            dump_words(c, 0, sec->words, n, sec->kind == SEC_TEXT);
        }
    }
}

/* -h, -t and -r: the sections, the symbols and the relocations of an object. */
static void show_object(const Object *o, int hdr, int syms, int rels) {
    unsigned long i;
    if (hdr) {
        printf("Idx Name             Size     Kind\n");
        for (i = 0; i < o->nsections; i++) {
            printf("%3lu %-16s %08lx %s\n", i, o->sections[i].name, o->sections[i].size,
                   kind_names[o->sections[i].kind]);
        }
    }
    if (syms) {
        printf("Idx Value    Section  Bind    Name\n");
        for (i = 0; i < o->nsymbols; i++) {
            const ObjSymbol *y = &o->symbols[i];
            printf("%3lu %08lx %-8s %-7s %s\n", i, y->value,
                   y->section == OBJ_UNDEF ? "*UND*" : o->sections[y->section].name,
                   y->global ? "global" : "local", y->name);
        }
    }
    if (rels) {
        printf("Section  Offset   Kind      Symbol\n");
        for (i = 0; i < o->nrelocs; i++) {
            const ObjReloc *r = &o->relocs[i];
            printf("%-8s %08lx %-9s %s%+lld\n", o->sections[r->section].name, r->offset,
                   reloc_names[r->kind], o->symbols[r->symbol].name, r->addend);
        }
    }
}

/* --trace: "[cycle] pc word [what it did]" becomes "[cycle] label+offset  instruction  ; what
   it did". There is a cycle when the third field is a word; the rest of the line is kept. */
static void run_trace(Ctx *c, const char *path) {
    FILE *f = fopen(path, "r");
    char line[1024], t0[64], t1[64], t2[64], target[300];
    if (!f) {
        die("cannot read ", path);
    }
    while (fgets(line, sizeof line, f)) {
        int n0 = 0, n1 = 0, n2 = 0, n, cycled;
        unsigned long pc, w;
        const char *p, *where;
        Insn in = {0};
        if (strstr(line, " reset")) {
            fputs(line, stdout);
            continue;
        }
        t0[0] = t1[0] = t2[0] = '\0';
        sscanf(line, "%63s%n %63s%n %63s%n", t0, &n0, t1, &n1, t2, &n2);
        cycled = strlen(t2) == 8 && strspn(t2, "0123456789abcdefABCDEF") == 8;
        if (cycled) {
            printf("%s ", t0);
            n = n2;
            p = t1;
            w = strtoul(t2, NULL, 16);
        } else {
            n = n1;
            p = t0;
            w = strtoul(t1, NULL, 16);
        }
        pc = strtoul(p, NULL, 16);
        where = name_for(c, pc, target, sizeof target);
        printf("%s  ", where ? where : p);
        if (decode(w, &in)) {
            print_insn(&in, target_named(c, pc, &in, target, sizeof target));
        } else {
            printf(".word 0x%08lx  ; not an instruction", w);
        }
        while (line[n] == ' ') {
            n++;
        }
        if (line[n] && line[n] != '\n') {
            printf("  ; %s", line + n);
        } else {
            putchar('\n');
        }
    }
    fclose(f);
}

int main(int argc, char **argv) {
    int dis = 0, syms = 0, hdr = 0, rels = 0, have_base = 0, have_map_base = 0, i;
    unsigned long base = 0, map_base = 0, n, len;
    const char *map = NULL, *trace = NULL, *file = NULL;
    unsigned char *bytes;
    Ctx c;
    memset(&c, 0, sizeof c);
    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        int more = i + 1 < argc;
        if (!strcmp(a, "-d")) {
            dis = 1;
        } else if (!strcmp(a, "-t")) {
            syms = 1;
        } else if (!strcmp(a, "-h")) {
            hdr = 1;
        } else if (!strcmp(a, "-r")) {
            rels = 1;
        } else if (!strcmp(a, "--asm")) {
            c.asm_mode = 1;
        } else if (!strcmp(a, "--base") && more) {
            base = strtoul(argv[++i], NULL, 0);
            have_base = 1;
        } else if (!strcmp(a, "--map") && more) {
            map = argv[++i];
        } else if (!strcmp(a, "--trace") && more) {
            trace = argv[++i];
        } else if (a[0] == '-' && a[1]) {
            fputs(usage, stderr);
            return 2;
        } else {
            file = a;
        }
    }
    if (map) {
        load_map(&c, map, &map_base, &have_map_base);
    }
    if (trace) {
        run_trace(&c, trace);
        return 0;
    }
    if (!file) {
        fputs(usage, stderr);
        return 2;
    }
    bytes = obj_read_bytes(file, &len);
    if (!bytes) {
        die("cannot read ", file);
    }
    if (len >= AR_MAGIC_BYTES && memcmp(bytes, AR_MAGIC, AR_MAGIC_BYTES) == 0) {
        die(file, ": an archive: give one of its objects");
    }
    if (len >= 4 && memcmp(bytes, "B32O", 4) == 0) {
        Member *members = NULL;
        unsigned long count = 0;
        int is_archive = 0;
        char err[256];
        free(bytes);
        if (obj_read_file(file, &is_archive, &members, &count, err, sizeof err)) {
            die(err, "");
        }
        if (!dis && !syms && !hdr && !rels) {
            dis = 1;
        }
        show_object(&members[0].obj, hdr, syms, rels);
        if (dis) {
            dump_object(&c, &members[0].obj);
        }
        members_release(members, count);
        return 0;
    }
    if (syms || hdr || rels) {
        die("-t, -h and -r need an object file: ", file);
    }
    if (len % 4) {
        die(file, ": not a whole number of words");
    }
    n = len / 4;
    {
        unsigned long *words = xalloc(n * sizeof *words), k;
        for (k = 0; k < n; k++) {
            const unsigned char *b = bytes + 4 * k;
            words[k] = (unsigned long)b[0] | (unsigned long)b[1] << 8 |
                       (unsigned long)b[2] << 16 | (unsigned long)b[3] << 24;
        }
        free(bytes);
        if (c.nsecs) {
            dump_image(&c, have_base ? base : map_base, words, n);
        } else {
            dump_words(&c, have_base ? base : map_base, words, n, 1);
        }
        free(words);
    }
    return 0;
}
