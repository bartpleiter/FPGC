/* b32objdump, the disassembler. It shows an object file (b32as -c), or an image with its map
   (b32ld --map), as assembly; or names the instructions of a trace of b32emu or b32sim.
   decode.c decodes a word. */
#include <stdio.h>
#include <stdlib.h>

#include "archive.h"
#include "decode.h"
#include "util.h"

const char *program_name = "b32objdump";

static const char *kind_names[] = {"text", "rodata", "data", "bss"};
static const char *reloc_names[] = {"", "ABS32", "LO16", "HI16", "BRANCH16", "JUMP27",
                                    "SAVPC16", "ABS16"};

/* A name at an address: a label of an object's section, or a symbol of the map. */
typedef struct {
    unsigned long address;
    const char *name;
    int global;
} Label;

/* A section of the map. */
typedef struct {
    unsigned long address, size;
    int kind;
} MapSection;

/* The labels, sorted by address, with the globals first at the same address. */
static Label *labels;
static unsigned long n_labels, cap_labels;

static MapSection *map_sections;
static unsigned long n_map_sections, cap_map_sections;

/* The address after the image of the map. */
static unsigned long image_end;

/* The object and section being shown, for their relocations. NULL for an image. */
static const Object *object;
static unsigned long section;

static void usage(void) {
    fprintf(stderr, "usage: b32objdump [-d] [-t] [-h] [-r] [--base ADDR] [--map FILE] FILE\n"
                    "       b32objdump --trace FILE [--map FILE]\n");
    exit(2);
}

static void add_label(unsigned long address, const char *name, int global) {
    labels = grow(labels, n_labels, &cap_labels, sizeof *labels);
    labels[n_labels].address = address;
    labels[n_labels].name = name;
    labels[n_labels].global = global;
    n_labels++;
}

static int by_address(const void *a, const void *b) {
    const Label *x = a, *y = b;
    if (x->address != y->address) {
        return x->address < y->address ? -1 : 1;
    }
    return y->global - x->global;
}

/* "name" or "name+offset" for the last label at or below address, or NULL when there is none
   or the address is outside the image of the map. */
static const char *name_for(unsigned long address, char *buf, unsigned long size) {
    unsigned long lo = 0, hi = n_labels;
    if (n_map_sections && address >= image_end) {
        return NULL;
    }
    while (lo < hi) {
        unsigned long mid = (lo + hi) / 2;
        if (labels[mid].address <= address) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    if (lo == 0) {
        return NULL;
    }
    lo--;
    while (lo > 0 && labels[lo - 1].address == labels[lo].address) {
        lo--;
    }
    if (address == labels[lo].address) {
        snprintf(buf, size, "%s", labels[lo].name);
    } else {
        snprintf(buf, size, "%s+%lu", labels[lo].name, address - labels[lo].address);
    }
    return buf;
}

/* Read a map of b32ld: its symbols become labels, and its sections tell code from data. The
   first section is the base of the image. */
static void read_map(const char *path, unsigned long *base) {
    FILE *f = fopen(path, "r");
    char line[1024], name[512], kind_name[16];
    unsigned long address, size;
    char kind;
    int k;
    if (!f) {
        die("cannot read %s", path);
    }
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "%lx %c %511s", &address, &kind, name) != 3) {
            continue;
        }
        if (kind == 'g' || kind == 'l') {
            char *copy = xmalloc(strlen(name) + 1);
            strcpy(copy, name);
            add_label(address, copy, kind == 'g');
        } else if (kind == 's' && sscanf(line, "%*x %*c %*s %*s %lu %15s", &size, kind_name) == 2) {
            if (n_map_sections == 0) {
                *base = address;
            }
            map_sections = grow(map_sections, n_map_sections, &cap_map_sections,
                                sizeof *map_sections);
            map_sections[n_map_sections].address = address;
            map_sections[n_map_sections].size = size;
            for (k = 0; k < 4 && !streq(kind_name, kind_names[k]); k++) {
            }
            map_sections[n_map_sections].kind = k;
            n_map_sections++;
            image_end = address + size;
        }
    }
    fclose(f);
    qsort(labels, n_labels, sizeof *labels, by_address);
}

/* The relocation of the word at offset of the section being shown, or NULL. */
static const ObjReloc *reloc_at(unsigned long offset) {
    unsigned long i;
    for (i = 0; object && i < object->nrelocs; i++) {
        if (object->relocs[i].section == section && object->relocs[i].offset == offset) {
            return &object->relocs[i];
        }
    }
    return NULL;
}

/* The label that a branch or a relative jump at address goes to, or NULL to print the
   number. */
static const char *target_name(unsigned long address, const Insn *in, char *buf,
                               unsigned long size) {
    if (!(in->form == F_BRANCH || (in->form == F_JUMP && in->rel))) {
        return NULL;
    }
    return name_for(address + (unsigned long)in->imm, buf, size);
}

/* Print an instruction, with name in place of its constant when name isn't NULL. */
static void print_insn(const Insn *in, const char *name) {
    char number[32];
    const char *k = name;
    if (!k) {
        snprintf(number, sizeof number, "%ld", in->imm);
        k = number;
    }
    switch (in->form) {
    case F_BARE: printf("%s", in->mnem); break;
    case F_RRR: printf("%s r%d r%d r%d", in->mnem, in->a, in->b, in->c); break;
    case F_NOT: printf("not r%d r%d", in->a, in->c); break;
    case F_RIR: printf("%s r%d %s r%d", in->mnem, in->a, k, in->c); break;
    case F_LOAD: printf("%s %s r%d", in->mnem, k, in->c); break;
    case F_READ:
    case F_WRITE: printf("%s %s r%d r%d", in->mnem, k, in->a, in->c); break;
    case F_BRANCH: printf("%s r%d r%d %s", in->mnem, in->a, in->b, k); break;
    case F_JUMP: printf("%s %s", (name || !in->rel) ? "jump" : "jumpo", k); break;
    case F_JUMPR: printf("%s %s r%d", in->mnem, k, in->b); break;
    case F_SAVPC: printf("savpc %s r%d", k, in->c); break;
    case F_REG: printf("%s r%d", in->mnem, in->a); break;
    default: break;
    }
}

/* Print n words at address, a line each: the address, the word, and the instruction, or
   .word when code is 0 or the word isn't one. The labels go above their address, and a word
   with a relocation shows its symbol. */
static void dump_words(unsigned long address, const unsigned long *words, unsigned long n,
                       int code) {
    unsigned long i, li = 0;
    char buf[300];
    for (i = 0; i < n; i++, address += 4) {
        const ObjReloc *r = reloc_at(4 * i);
        const char *name = NULL;
        Insn in;
        int is_insn = code && decode(words[i], &in);
        for (; li < n_labels && labels[li].address <= address; li++) {
            if (labels[li].address == address) {
                printf("%s:\n", labels[li].name);
            }
        }
        if (r) {
            const ObjSymbol *s = &object->symbols[r->symbol];
            if (r->addend) {
                snprintf(buf, sizeof buf, "%s%+lld", s->name, r->addend);
            } else {
                snprintf(buf, sizeof buf, "%s", s->name);
            }
            name = buf;
        } else if (is_insn) {
            name = target_name(address, &in, buf, sizeof buf);
        }
        printf("%08lx %08lx  ", address, words[i]);
        if (is_insn) {
            print_insn(&in, name);
        } else if (name) {
            printf(".word %s", name);
        } else {
            printf(".word 0x%08lx", words[i]);
            if (code) {
                printf("  ; not an instruction");
            }
        }
        if (r) {
            printf("  ; reloc %s", reloc_names[r->kind]);
        }
        putchar('\n');
    }
}

/* An image with a map: text as instructions, rodata and data as words, and bss as one line,
   as the image holds it as zeros. Words outside the sections are shown as words. */
static void dump_image(unsigned long base, const unsigned long *words, unsigned long n) {
    unsigned long pos = 0, s, li;
    for (s = 0; s < n_map_sections; s++) {
        const MapSection *m = &map_sections[s];
        unsigned long lo = (m->address - base) / 4, hi = lo + m->size / 4;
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
            dump_words(base + 4 * pos, words + pos, lo - pos, 0);
        }
        if (m->kind == SEC_BSS) {
            for (li = 0; li < n_labels; li++) {
                if (labels[li].address == m->address) {
                    printf("%s:\n", labels[li].name);
                }
            }
            printf("%08lx  .zero %lu bytes, no contents\n", m->address, m->size);
        } else if (hi > lo) {
            dump_words(base + 4 * lo, words + lo, hi - lo, m->kind == SEC_TEXT);
        }
        if (hi > pos) {
            pos = hi;
        }
    }
    if (pos < n) {
        dump_words(base + 4 * pos, words + pos, n - pos, 0);
    }
}

/* -d on an object: each section, with its labels. */
static void dump_object(const Object *o) {
    unsigned long i;
    object = o;
    for (section = 0; section < o->nsections; section++) {
        const ObjSection *s = &o->sections[section];
        printf("%sDisassembly of section %s (%s):\n", section ? "\n" : "", s->name,
               kind_names[s->kind]);
        n_labels = 0;
        for (i = 0; i < o->nsymbols; i++) {
            if (o->symbols[i].section == section) {
                add_label(o->symbols[i].value, o->symbols[i].name, o->symbols[i].global);
            }
        }
        qsort(labels, n_labels, sizeof *labels, by_address);
        if (s->kind != SEC_BSS) {
            dump_words(0, s->words, s->size / 4, s->kind == SEC_TEXT);
        } else {
            printf("        .zero %lu words, no contents\n", s->size / 4);
        }
    }
}

/* -h, -t and -r: the sections, the symbols and the relocations of an object. */
static void show_tables(const Object *o, int sections, int symbols, int relocs) {
    unsigned long i;
    if (sections) {
        printf("Idx Name             Size     Kind\n");
        for (i = 0; i < o->nsections; i++) {
            printf("%3lu %-16s %08lx %s\n", i, o->sections[i].name, o->sections[i].size,
                   kind_names[o->sections[i].kind]);
        }
    }
    if (symbols) {
        printf("Idx Value    Section  Bind    Name\n");
        for (i = 0; i < o->nsymbols; i++) {
            const ObjSymbol *s = &o->symbols[i];
            printf("%3lu %08lx %-8s %-7s %s\n", i, s->value,
                   s->section == OBJ_UNDEF ? "*UND*" : o->sections[s->section].name,
                   s->global ? "global" : "local", s->name);
        }
    }
    if (relocs) {
        printf("Section  Offset   Kind      Symbol\n");
        for (i = 0; i < o->nrelocs; i++) {
            const ObjReloc *r = &o->relocs[i];
            printf("%-8s %08lx %-9s %s%+lld\n", o->sections[r->section].name, r->offset,
                   reloc_names[r->kind], o->symbols[r->symbol].name, r->addend);
        }
    }
}

/* --trace: each line "[cycle] pc word [what it did]" becomes "[cycle] label+offset
   instruction  ; what it did". A line has a cycle when its third field is a word. */
static void show_trace(const char *path) {
    FILE *f = fopen(path, "r");
    char line[1024], t0[64], t1[64], t2[64], where[300], target[300];
    if (!f) {
        die("cannot read %s", path);
    }
    while (fgets(line, sizeof line, f)) {
        int n0 = 0, n1 = 0, n2 = 0, rest, has_cycle;
        const char *pc_text, *name;
        unsigned long pc, word;
        Insn in;
        if (strstr(line, " reset")) {
            fputs(line, stdout);
            continue;
        }
        t0[0] = t1[0] = t2[0] = '\0';
        sscanf(line, "%63s%n %63s%n %63s%n", t0, &n0, t1, &n1, t2, &n2);
        has_cycle = strlen(t2) == 8 && strspn(t2, "0123456789abcdefABCDEF") == 8;
        if (has_cycle) {
            printf("%s ", t0);
        }
        pc_text = has_cycle ? t1 : t0;
        word = strtoul(has_cycle ? t2 : t1, NULL, 16);
        rest = has_cycle ? n2 : n1;
        pc = strtoul(pc_text, NULL, 16);
        name = name_for(pc, where, sizeof where);
        printf("%s  ", name ? name : pc_text);
        if (decode(word, &in)) {
            print_insn(&in, target_name(pc, &in, target, sizeof target));
        } else {
            printf(".word 0x%08lx  ; not an instruction", word);
        }
        while (line[rest] == ' ') {
            rest++;
        }
        if (line[rest] && line[rest] != '\n') {
            printf("  ; %s", line + rest);
        } else {
            putchar('\n');
        }
    }
    fclose(f);
}

int main(int argc, char **argv) {
    int disassemble = 0, symbols = 0, sections = 0, relocs = 0, has_base = 0, i;
    unsigned long base = 0, map_base = 0, len, n, k, *words;
    const char *map = NULL, *trace = NULL, *file = NULL;
    char *bytes;
    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        int more = i + 1 < argc;
        if (streq(a, "-d")) {
            disassemble = 1;
        } else if (streq(a, "-t")) {
            symbols = 1;
        } else if (streq(a, "-h")) {
            sections = 1;
        } else if (streq(a, "-r")) {
            relocs = 1;
        } else if (streq(a, "--base") && more) {
            base = strtoul(argv[++i], NULL, 0);
            has_base = 1;
        } else if (streq(a, "--map") && more) {
            map = argv[++i];
        } else if (streq(a, "--trace") && more) {
            trace = argv[++i];
        } else if (a[0] == '-' && a[1]) {
            usage();
        } else {
            file = a;
        }
    }
    if (map) {
        read_map(map, &map_base);
    }
    if (trace) {
        show_trace(trace);
        return 0;
    }
    if (!file) {
        usage();
    }

    bytes = read_file(file, &len);
    if (len >= AR_MAGIC_SIZE && memcmp(bytes, AR_MAGIC, AR_MAGIC_SIZE) == 0) {
        die("%s: an archive: give one of its objects", file);
    }
    if (len >= 4 && memcmp(bytes, "B32O", 4) == 0) {
        Object *o = xmalloc(sizeof *o);
        obj_parse(bytes, len, file, o);
        show_tables(o, sections, symbols, relocs);
        if (disassemble || !(symbols || sections || relocs)) {
            dump_object(o);
        }
        return 0;
    }
    if (symbols || sections || relocs) {
        die("-t, -h and -r need an object file: %s", file);
    }
    if (len % 4) {
        die("%s: not a whole number of words", file);
    }

    /* An image: its sections from the map, or else all of it as code. */
    n = len / 4;
    words = xmalloc(n * sizeof *words);
    for (k = 0; k < n; k++) {
        const unsigned char *b = (const unsigned char *)bytes + 4 * k;
        words[k] = b[0] | (unsigned long)b[1] << 8 | (unsigned long)b[2] << 16 |
                   (unsigned long)b[3] << 24;
    }
    if (!has_base) {
        base = map_base;
    }
    if (n_map_sections) {
        dump_image(base, words, n);
    } else {
        dump_words(base, words, n, 1);
    }
    return 0;
}
