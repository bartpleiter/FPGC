/* b32as: the labels and constants, by name, in a hash table. */
#include "asm.h"

#define BUCKETS 4096

static Symbol *buckets[BUCKETS];

/* The labels in the order they were added, which is their order in the object. */
Symbol **labels;
int n_labels;
static int cap_labels;

static unsigned long hash(const char *s) {
    unsigned long h = 5381;
    while (*s) {
        h = h * 33 + (unsigned char)*s++;
    }
    return h % BUCKETS;
}

Symbol *find_symbol(const char *name) {
    Symbol *s;
    for (s = buckets[hash(name)]; s; s = s->next) {
        if (streq(s->name, name)) {
            return s;
        }
    }
    return NULL;
}

/* Add a symbol whose name isn't taken. A label starts out undefined, in no section. */
Symbol *add_symbol(const char *name, int is_constant) {
    Symbol *s = xmalloc(sizeof *s);
    unsigned long b = hash(name);
    memset(s, 0, sizeof *s);
    s->name = name;
    s->is_constant = is_constant;
    s->section = -1;
    s->index = -1;
    if (!is_constant) {
        if (n_labels == cap_labels) {
            cap_labels = cap_labels ? 2 * cap_labels : 256;
            labels = xrealloc(labels, cap_labels * sizeof *labels);
        }
        s->index = n_labels;
        labels[n_labels++] = s;
    }
    s->next = buckets[b];
    buckets[b] = s;
    return s;
}
