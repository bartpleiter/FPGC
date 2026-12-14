/* b32ld: choosing the objects, laying them out, and filling in the relocations.

   Every object file goes into the link. An archive member goes in when it defines a name that
   is used but not defined yet, which can make more members of that archive needed. Two
   definitions of a global name are an error, and so is a used name that nothing defines.

   The image has all text sections first, then rodata, data and bss, each in the order of the
   objects. bss is in the image as zero words. */
#include <stdio.h>
#include <stdlib.h>

#include "link.h"
#include "util.h"

#define BUCKETS 4096

/* A global name has no input yet when it is only used, and the linker's own names have none. */
enum { NOT_DEFINED = -1, BY_LINKER = -2 };

/* An object in the link: where each of its sections goes, and whether it goes into the image
   at all. */
typedef struct {
    const char *path;
    const Object *obj;
    unsigned long *start;
    char *keep;
} Input;

/* A global name, and where it is defined: a section and an offset in an input, or for a
   linker's name its address in value. */
typedef struct Global {
    const char *name;
    int input;
    unsigned long section, value;
    struct Global *next;
} Global;

static Global *globals[BUCKETS];
static Input *inputs;
static int n_inputs;
static unsigned long cap_inputs;

static Global *find_global(const char *name) {
    Global *g;
    for (g = globals[hash(name) % BUCKETS]; g; g = g->next) {
        if (streq(g->name, name)) {
            return g;
        }
    }
    return NULL;
}

/* The global with this name, added as not defined when there is none yet. */
static Global *global(const char *name) {
    Global *g = find_global(name);
    if (!g) {
        unsigned long b = hash(name) % BUCKETS;
        g = xmalloc(sizeof *g);
        g->name = name;
        g->input = NOT_DEFINED;
        g->next = globals[b];
        globals[b] = g;
    }
    return g;
}

static void define(Global *g, int input, unsigned long section, unsigned long value,
                   const char *where) {
    if (g->input == BY_LINKER) {
        die("multiple definition of %s (in %s, first defined in the linker)", g->name, where);
    }
    if (g->input != NOT_DEFINED) {
        die("multiple definition of %s (in %s, first defined in %s)", g->name, where,
            inputs[g->input].path);
    }
    g->input = input;
    g->section = section;
    g->value = value;
}

/* Add an object to the link, with the names it defines and uses. */
static void take(const Member *m) {
    const Object *o = &m->obj;
    unsigned long i;
    Input *in;
    inputs = grow(inputs, (unsigned long)n_inputs, &cap_inputs, sizeof *inputs);
    in = &inputs[n_inputs++];
    in->path = m->path;
    in->obj = o;
    in->start = xmalloc(o->nsections * sizeof *in->start);
    in->keep = xmalloc(o->nsections);
    for (i = 0; i < o->nsymbols; i++) {
        const ObjSymbol *s = &o->symbols[i];
        if (s->section == OBJ_UNDEF) {
            global(s->name);
        } else if (s->global) {
            define(global(s->name), n_inputs - 1, s->section, s->value, in->path);
        }
    }
}

/* Whether an object defines a name that is used but not defined yet. */
static int needed(const Object *o) {
    unsigned long i;
    for (i = 0; i < o->nsymbols; i++) {
        const ObjSymbol *s = &o->symbols[i];
        Global *g;
        if (s->global && s->section != OBJ_UNDEF) {
            g = find_global(s->name);
            if (g && g->input == NOT_DEFINED) {
                return 1;
            }
        }
    }
    return 0;
}

/* Go through the members of an archive in order, taking each one that is needed, until a pass
   takes none. */
static void take_needed(const File *f) {
    char *taken = xmalloc((unsigned long)f->count);
    int k, again;
    memset(taken, 0, (unsigned long)f->count);
    do {
        again = 0;
        for (k = 0; k < f->count; k++) {
            if (!taken[k] && needed(&f->members[k].obj)) {
                take(&f->members[k]);
                taken[k] = again = 1;
            }
        }
    } while (again);
}

/* The section that relocation r of input i points into, or 0 when it points at a name that no
   input defines. */
static int target(int i, const ObjReloc *r, int *input, unsigned long *section) {
    const ObjSymbol *s = &inputs[i].obj->symbols[r->symbol];
    Global *g;
    if (s->section != OBJ_UNDEF) {
        *input = i;
        *section = s->section;
        return 1;
    }
    g = find_global(s->name);
    if (g && g->input >= 0) {
        *input = g->input;
        *section = g->section;
        return 1;
    }
    return 0;
}

/* --gc-sections: keep the first text section of the first object, where the program starts,
   and every section that a kept section points into, until no more are found. */
static void keep_reached(void) {
    const Object *first = inputs[0].obj;
    unsigned long j, k;
    int i, input, again;
    for (j = 0; j < first->nsections && first->sections[j].kind != SEC_TEXT; j++) {
    }
    if (j == first->nsections) {
        die("%s has no text section, so --gc-sections has no start (the program starts in the "
            "first object)", inputs[0].path);
    }
    inputs[0].keep[j] = 1;
    do {
        again = 0;
        for (i = 0; i < n_inputs; i++) {
            for (k = 0; k < inputs[i].obj->nrelocs; k++) {
                const ObjReloc *r = &inputs[i].obj->relocs[k];
                if (inputs[i].keep[r->section] && target(i, r, &input, &j) &&
                    !inputs[input].keep[j]) {
                    inputs[input].keep[j] = again = 1;
                }
            }
        }
    } while (again);
}

/* Give the kept sections of one kind their addresses, from address on. Returns the address
   after them. */
static unsigned long lay_out(int kind, unsigned long address) {
    unsigned long j;
    int i;
    for (i = 0; i < n_inputs; i++) {
        for (j = 0; j < inputs[i].obj->nsections; j++) {
            if (inputs[i].keep[j] && inputs[i].obj->sections[j].kind == kind) {
                inputs[i].start[j] = address;
                address += inputs[i].obj->sections[j].size;
            }
        }
    }
    return address;
}

/* The linker's own names, for the start code: where bss starts and ends, and the end of the
   image. */
static void define_linker_names(unsigned long bss_start, unsigned long end) {
    define(global("__bss_start"), BY_LINKER, 0, bss_start, "the linker");
    define(global("__bss_end"), BY_LINKER, 0, end, "the linker");
    define(global("__end"), BY_LINKER, 0, end, "the linker");
}

/* The address of symbol number sym of input i. */
static unsigned long address_of(int i, unsigned long sym) {
    const ObjSymbol *s = &inputs[i].obj->symbols[sym];
    Global *g;
    if (s->section != OBJ_UNDEF) {
        return inputs[i].start[s->section] + s->value;
    }
    g = find_global(s->name);
    if (!g || g->input == NOT_DEFINED) {
        die("undefined %s (used in %s)", s->name, inputs[i].path);
    }
    if (g->input == BY_LINKER) {
        return g->value;
    }
    return inputs[g->input].start[g->section] + g->value;
}

/* Put the value of a relocation into its word, which is at address pc. Returns NULL, or what
   is wrong. */
static const char *patch(unsigned long *word, int kind, long long value, long long pc) {
    long long offset = value - pc;
    switch (kind) {
    case RELOC_ABS32:
        *word = (unsigned long)value & 0xFFFFFFFFUL;
        return NULL;
    case RELOC_LO16:
        *word |= ((unsigned long)value & 0xFFFF) << 8;
        return NULL;
    case RELOC_HI16:
        *word |= ((unsigned long)value >> 16 & 0xFFFF) << 8;
        return NULL;
    case RELOC_ABS16:
        if (value < 0 || value > 0xFFFF) {
            return "the address does not fit in 16 bits";
        }
        *word |= (unsigned long)value << 8;
        return NULL;
    case RELOC_BRANCH16:
        if (offset < -0x8000 || offset > 0x7FFF) {
            return "the branch does not reach it";
        }
        *word |= ((unsigned long)offset & 0xFFFF) << 12;
        return NULL;
    case RELOC_JUMP27:
        if (offset < -0x4000000 || offset > 0x3FFFFFF) {
            return "the jump does not reach it";
        }
        *word |= ((unsigned long)offset & 0x7FFFFFF) << 1;
        return NULL;
    default:
        if (offset < -0x8000 || offset > 0x7FFF) {
            return "the savpc offset does not fit in 16 bits";
        }
        *word |= ((unsigned long)offset & 0xFFFF) << 12;
        return NULL;
    }
}

/* Copy the kept sections into the image, and fill in their relocations. */
static void fill(unsigned long *image, unsigned long base) {
    unsigned long j, k;
    int i;
    for (i = 0; i < n_inputs; i++) {
        const Object *o = inputs[i].obj;
        for (j = 0; j < o->nsections; j++) {
            if (inputs[i].keep[j] && o->sections[j].kind != SEC_BSS) {
                memcpy(image + (inputs[i].start[j] - base) / 4, o->sections[j].words,
                       o->sections[j].size / 4 * sizeof *image);
            }
        }
        for (k = 0; k < o->nrelocs; k++) {
            const ObjReloc *r = &o->relocs[k];
            unsigned long pc = inputs[i].start[r->section] + r->offset;
            const char *wrong;
            if (!inputs[i].keep[r->section]) {
                continue;
            }
            wrong = patch(&image[(pc - base) / 4], r->kind,
                          (long long)address_of(i, r->symbol) + r->addend, (long long)pc);
            if (wrong) {
                die("%s: %s: %s", inputs[i].path, o->symbols[r->symbol].name, wrong);
            }
        }
    }
}

unsigned long *link_files(const File *files, int n, unsigned long base, int gc,
                          unsigned long *count) {
    unsigned long end, bss_start, *image;
    int i, kind;
    if (base % 4) {
        die("the base is not a multiple of 4");
    }
    for (i = 0; i < n; i++) {
        if (files[i].is_archive) {
            take_needed(&files[i]);
        } else {
            take(&files[i].members[0]);
        }
    }
    for (i = 0; i < n_inputs; i++) {
        memset(inputs[i].keep, !gc, inputs[i].obj->nsections);
    }
    if (gc && n_inputs > 0) {
        keep_reached();
    }
    bss_start = base;
    for (kind = SEC_TEXT; kind < SEC_BSS; kind++) {
        bss_start = lay_out(kind, bss_start);
    }
    end = lay_out(SEC_BSS, bss_start);
    if (end - base > IMAGE_LIMIT) {
        die("the image is %lu bytes, more than the 64 MiB of SDRAM", end - base);
    }
    define_linker_names(bss_start, end);
    *count = (end - base) / 4;
    image = xmalloc(*count * sizeof *image);
    memset(image, 0, *count * sizeof *image);
    fill(image, base);
    return image;
}

/* A line of the map. Sections are added first, in the order of the layout, and then the
   symbols, so that sorting by address and then by seq puts a section before its symbols. */
typedef struct {
    unsigned long address, seq;
    const char *name, *path;
    const ObjSection *section;
    int global;
} MapLine;

static int by_address(const void *a, const void *b) {
    const MapLine *x = a, *y = b;
    if (x->address != y->address) {
        return x->address < y->address ? -1 : 1;
    }
    return x->seq < y->seq ? -1 : 1;
}

/* The map, sorted by address:
     ADDRESS s SECTION OBJECT SIZE KIND   a section
     ADDRESS g NAME OBJECT                a global symbol (l for a local one) */
void write_map(const char *path) {
    static const char *kinds[] = {"text", "rodata", "data", "bss"};
    FILE *f = fopen(path, "w");
    MapLine *lines = NULL;
    unsigned long n = 0, cap = 0, j;
    int kind, i;
    if (!f) {
        die("cannot write %s", path);
    }
    for (kind = SEC_TEXT; kind <= SEC_BSS; kind++) {
        for (i = 0; i < n_inputs; i++) {
            for (j = 0; j < inputs[i].obj->nsections; j++) {
                const ObjSection *s = &inputs[i].obj->sections[j];
                if (inputs[i].keep[j] && s->kind == kind) {
                    lines = grow(lines, n, &cap, sizeof *lines);
                    lines[n].address = inputs[i].start[j];
                    lines[n].seq = n;
                    lines[n].name = s->name;
                    lines[n].path = inputs[i].path;
                    lines[n].section = s;
                    n++;
                }
            }
        }
    }
    for (i = 0; i < n_inputs; i++) {
        for (j = 0; j < inputs[i].obj->nsymbols; j++) {
            const ObjSymbol *s = &inputs[i].obj->symbols[j];
            if (s->section != OBJ_UNDEF && inputs[i].keep[s->section]) {
                lines = grow(lines, n, &cap, sizeof *lines);
                lines[n].address = inputs[i].start[s->section] + s->value;
                lines[n].seq = n;
                lines[n].name = s->name;
                lines[n].path = inputs[i].path;
                lines[n].section = NULL;
                lines[n].global = s->global;
                n++;
            }
        }
    }
    qsort(lines, n, sizeof *lines, by_address);
    for (j = 0; j < n; j++) {
        const MapLine *l = &lines[j];
        if (l->section) {
            fprintf(f, "%08lx s %s %s %lu %s\n", l->address, l->name, l->path, l->section->size,
                    kinds[l->section->kind]);
        } else {
            fprintf(f, "%08lx %c %s %s\n", l->address, l->global ? 'g' : 'l', l->name, l->path);
        }
    }
    if (ferror(f) | fclose(f)) {
        die("cannot write %s", path);
    }
}
