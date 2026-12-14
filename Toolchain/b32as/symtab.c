/* b32as: the symbol table. Labels and constants by name, in a hash table that grows
   with the number of symbols. */
#include <string.h>

#include "asm.h"

static Sym **buckets;
static int nbuckets;
static int nsyms;

/* The labels in the order they were made: label i has index i in the object. */
static Sym **labels;
static int nlabels;
static int cap_labels;

/* A hash of a name (djb2). */
static unsigned long hash(const char *s) {
    unsigned long h = 5381;
    while (*s) {
        h = h * 33 + (unsigned char)*s++;
    }
    return h;
}

/* The symbol with this name, or NULL. */
Sym *sym_find(const char *name) {
    Sym *s;
    unsigned long h;
    if (!nbuckets) {
        return NULL;
    }
    h = hash(name);
    for (s = buckets[h % nbuckets]; s; s = s->next) {
        if (s->hash == h && SAME(s->name, name)) {
            return s;
        }
    }
    return NULL;
}

/* Double the number of buckets, and move every symbol into its new bucket. */
static void grow(void) {
    int n = nbuckets ? 2 * nbuckets : 256;
    int i;
    Sym **nb = xmalloc(n * sizeof *nb);
    for (i = 0; i < n; i++) {
        nb[i] = NULL;
    }
    for (i = 0; i < nbuckets; i++) {
        Sym *s = buckets[i];
        while (s) {
            Sym *next = s->next;
            unsigned long b = s->hash % n;
            s->next = nb[b];
            nb[b] = s;
            s = next;
        }
    }
    if (buckets) {
        xfree(buckets);
    }
    buckets = nb;
    nbuckets = n;
}

/* Add a symbol. The caller has checked that the name is not taken. A label gets the next
   symbol index; it starts out undefined (in no section) until pass 1 places it. */
Sym *sym_add(const char *name, int kind, long long value) {
    Sym *s;
    unsigned long b;
    if (nsyms >= nbuckets) {
        grow();
    }
    s = perm_alloc(sizeof *s);
    s->name = perm_strndup(name, strlen(name));
    s->kind = kind;
    s->value = value;
    s->section = SYM_NO_SECTION;
    s->global = 0;
    s->index = -1;
    s->def_line = 0;
    s->hash = hash(name);
    if (kind == SYM_LABEL) {
        if (nlabels == cap_labels) {
            cap_labels = cap_labels ? 2 * cap_labels : 256;
            labels = xrealloc(labels, cap_labels * sizeof *labels);
        }
        s->index = nlabels;
        labels[nlabels++] = s;
    }
    b = s->hash % nbuckets;
    s->next = buckets[b];
    buckets[b] = s;
    nsyms++;
    return s;
}

/* The number of labels (the symbols of the object's table, undefined ones included). */
int sym_label_count(void) {
    return nlabels;
}

/* The label with this index. */
Sym *sym_label(int index) {
    return labels[index];
}
