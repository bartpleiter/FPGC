/* b32as: memory and errors. Every block is kept in a registry, so release_all frees
   them all, on success and on an error. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "asm.h"

const char *source_name = "<input>";

static void **blocks;
static int nblocks;
static int capblocks;

/* The chunk of perm_alloc that is being cut up. */
static char *arena_cur;
static unsigned long arena_left;

/* Stop with a message when memory runs out. */
static void out_of_memory(void) {
    fprintf(stderr, "b32as: out of memory\n");
    release_all();
    exit(1);
}

/* Add a block to the registry. */
static void keep(void *p) {
    if (nblocks == capblocks) {
        int cap = capblocks ? 2 * capblocks : 64;
        void **nb = realloc(blocks, cap * sizeof *nb);
        if (!nb) {
            out_of_memory();
        }
        blocks = nb;
        capblocks = cap;
    }
    blocks[nblocks++] = p;
}

/* Allocate `size` bytes, kept until release_all. */
void *xmalloc(unsigned long size) {
    void *p = malloc(size ? size : 1);
    if (!p) {
        out_of_memory();
    }
    keep(p);
    return p;
}

/* Resize a block made by xmalloc (or NULL, which allocates). */
void *xrealloc(void *old, unsigned long size) {
    void *p;
    int i;
    if (!old) {
        return xmalloc(size);
    }
    p = realloc(old, size ? size : 1);
    if (!p) {
        out_of_memory();
    }
    for (i = nblocks - 1; i >= 0; i--) {
        if (blocks[i] == old) {
            blocks[i] = p;
            break;
        }
    }
    return p;
}

/* Free a block made by xmalloc now. */
void xfree(void *p) {
    int i;
    for (i = nblocks - 1; i >= 0; i--) {
        if (blocks[i] == p) {
            blocks[i] = blocks[--nblocks];
            break;
        }
    }
    free(p);
}

/* Free every block, and the registry. */
void release_all(void) {
    int i;
    for (i = 0; i < nblocks; i++) {
        free(blocks[i]);
    }
    free(blocks);
    blocks = NULL;
    nblocks = 0;
    capblocks = 0;
    arena_cur = NULL;
    arena_left = 0;
}

/* Report an error at a source line (or without one when line is 0), and stop. */
void fail(int line, const char *msg) {
    if (line > 0) {
        fprintf(stderr, "%s:%d: %s\n", source_name, line, msg);
    } else {
        fprintf(stderr, "%s: %s\n", source_name, msg);
    }
    release_all();
    exit(1);
}

/* A copy of the first `len` characters of s. */
char *xstrndup(const char *s, unsigned long len) {
    char *p = xmalloc(len + 1);
    memcpy(p, s, len);
    p[len] = 0;
    return p;
}

/* Memory that is never freed one block at a time: small items (labels, names) come from
   chunks, so they cost their own bytes and no block header. release_all frees the chunks. */
void *perm_alloc(unsigned long size) {
    char *p;
    size = (size + 7) & ~7UL;
    if (size > arena_left) {
        unsigned long chunk = size > 16384 ? size : 16384;
        arena_cur = xmalloc(chunk);
        arena_left = chunk;
    }
    p = arena_cur;
    arena_cur += size;
    arena_left -= size;
    return p;
}

/* A copy of the first `len` characters of s, from perm_alloc. */
char *perm_strndup(const char *s, unsigned long len) {
    char *p = perm_alloc(len + 1);
    memcpy(p, s, len);
    p[len] = 0;
    return p;
}

/* Whether two strings are equal. */
int streq(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
