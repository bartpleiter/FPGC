/* util.c: the error, memory and string helpers of b32cc. */
#include "b32cc.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

/* the counting wrapper (--mem-stats). b32cc.h routes the malloc family of every cc/ file through mem_malloc &c below; this file needs the real ones. */
#undef malloc
#undef calloc
#undef realloc
#undef free
/* b32cc wants the C99 declarations back after the #undef */
extern void *malloc(size_t);
extern void *calloc(size_t, size_t);
extern void *realloc(void *, size_t);
extern void free(void *);

int mem_stats_on;
static int mem_kind = MEM_OTHER;
/* 64 bits so the totals cannot wrap on B32P4, where size_t is 32 bits */
static unsigned long long mem_alloced[MEM_KINDS], mem_live[MEM_KINDS], mem_live_total, mem_peak;
static unsigned long long m_at[MEM_KINDS]; /* the per-kind live bytes at the peak */

void mem_tag(int kind) { mem_kind = kind; }

/* the table of live allocations: open addressing on the pointer, a slot holds the
 * pointer and the size with the kind packed into the size's top bits (a
 * separate kind field made the entry 12 bytes on B32P4, and with ~400k live
 * allocations the table alone ate 12 of the heap's 32 MiB, so the model died with
 * 44% of the heap free; the heap holds at most 32 MiB, so 3 bits are enough for
 * the kind). p == NULL marks an empty slot, p == (void *)1 a tombstone */
#ifdef __B32P4__ /* b32cc: size_t is 32 bits, the heap is 32 MiB, so 3 kind bits fit */
typedef struct { void *p; size_t szk; } MEnt;
#define MENT_SZ(e)   ((e).szk & 0x1FFFFFFFu)
#define MENT_KIND(e) ((e).szk >> 29)
#define MENT_SET(e, ptr, sz, kind) do { (e).p = (ptr); (e).szk = ((size_t)(kind) << 29) | (size_t)(sz); } while (0)
#else
typedef struct { void *p; size_t sz; unsigned char kind; } MEnt;
#define MENT_SZ(e)   ((e).sz)
#define MENT_KIND(e) ((e).kind)
#define MENT_SET(e, ptr, sz, kind) do { (e).p = (ptr); (e).sz = (sz); (e).kind = (unsigned char)(kind); } while (0)
#endif
static MEnt *ment; static size_t mcap, mlive, mused; /* mused counts tombstones too */

#define ENT_EMPTY(e) ((e).p == NULL)
#define ENT_TOMB(e) ((e).p == (void *)1)

static size_t mhash(const void *p)
{
    return ((uintptr_t)p >> 3) * 0x9E3779B97F4A7C15ull >> 40;
}

static MEnt *ment_find(const void *p, int want_empty)
{
    size_t i = mhash(p) & (mcap - 1);
    for (;;) {
        if (ENT_EMPTY(ment[i]))
            return want_empty ? &ment[i] : NULL; /* empty: not there */
        if (ENT_TOMB(ment[i])) { /* tombstone */
            if (want_empty)
                return &ment[i];
        } else if (ment[i].p == p)
            return &ment[i];
        i = (i + 1) & (mcap - 1);
    }
}

static void ment_grow(void)
{
    MEnt *old = ment; size_t ocap = mcap;
    mcap *= 2;
    ment = calloc(mcap, sizeof *ment); /* raw: xcalloc would recurse into ment_ins */
    if (!ment)
        fatal("out of memory");
    mlive = mused = 0;
    for (size_t i = 0; i < ocap; i++)
        if (!ENT_EMPTY(old[i]) && !ENT_TOMB(old[i])) {
            MEnt *s = ment_find(old[i].p, 1);
            *s = old[i];
            mlive++;
            mused++;
        }
    free(old);
}

static void *ment_ins(void *p, size_t sz, int kind)
{
    if (mcap == 0) {
        mcap = 1024;
        ment = calloc(mcap, sizeof *ment);
        if (!ment)
            fatal("out of memory");
    }
    if ((mused + 1) * 4 > mcap * 3)
        ment_grow();
    size_t i = mhash(p) & (mcap - 1);
    for (;;) {
        if (ENT_EMPTY(ment[i]) || ENT_TOMB(ment[i])) {
            int tomb = ENT_TOMB(ment[i]);
            MENT_SET(ment[i], p, sz, kind);
            if (!tomb)
                mlive++;
            mused++;
            break;
        }
        i = (i + 1) & (mcap - 1);
    }
    return p;
}

static void ment_del(void *p)
{
    MEnt *e = ment_find(p, 0);
    if (e) {
        size_t sz = MENT_SZ(*e);
        int kind = MENT_KIND(*e);
        mem_live[kind] -= sz;
        mem_live_total -= sz;
        mlive--;
        e->p = (void *)1; /* tombstone; mused keeps it */
    }
}

static void mem_oom(size_t sz); /* defined after mem_knames */

static void *mem_new(size_t sz)
{
    void *p = malloc(sz ? sz : 1);
    if (!p) {
        if (mem_stats_on)
            mem_oom(sz);
        fatal("out of memory");
    }
#ifndef __B32P4__ /* on the model there is no table; libc's own counters give the peak */
    if (mem_stats_on) {
        mem_alloced[mem_kind] += sz;
        mem_live[mem_kind] += sz;
        mem_live_total += sz;
        if (mem_live_total > mem_peak) {
            mem_peak = mem_live_total;
            for (int k = 0; k < MEM_KINDS; k++)
                m_at[k] = mem_live[k];
        }
        ment_ins(p, sz, mem_kind);
    }
#endif
    return p;
}

void *mem_malloc(size_t n) { return mem_stats_on ? mem_new(n) : malloc(n ? n : 1); }

void *mem_calloc(size_t n, size_t sz)
{
    void *p;
    if (!mem_stats_on) { /* the real calloc: zero pages stay free */
        p = calloc(n ? n : 1, sz ? sz : 1);
        if (!p)
            fatal("out of memory");
        return p;
    }
    p = mem_malloc(n * sz);
    memset(p, 0, n * sz);
    return p;
}

void *mem_realloc(void *p, size_t n)
{
    if (!p)
        return mem_malloc(n); /* a fresh block, counted and stamped like mem_malloc's;
                               * the old raw realloc(NULL) left the block untagged, and the
                               * model's mem_free then read garbage from its header */
    if (!mem_stats_on)
        return realloc(p, n ? n : 1);
    {
#ifndef __B32P4__
    MEnt *e = mcap ? ment_find(p, 0) : NULL; /* no allocation yet: no table */
#endif
    void *q = realloc(p, n ? n : 1);
    if (!q) {
        mem_oom(n);
        fatal("out of memory");
    }
#ifndef __B32P4__
    if (e) { /* tracked: re-tag the block at its new size */
        size_t sz = MENT_SZ(*e);
        int kind = MENT_KIND(*e);
        mem_live[kind] -= sz;
        mem_live_total -= sz;
        e->p = (void *)1;
        mlive--;
        mem_alloced[kind] += n;
        mem_live[kind] += n;
        mem_live_total += n;
        if (mem_live_total > mem_peak) {
            mem_peak = mem_live_total;
            for (int k = 0; k < MEM_KINDS; k++)
                m_at[k] = mem_live[k];
        }
        ment_ins(q, n, kind);
    }
#endif
    return q;
    }
}

void mem_free(void *p)
{
    if (!mem_stats_on || !p) {
        free(p);
        return;
    }
#ifndef __B32P4__
    ment_del(p); /* on the model there is no table to delete from */
#endif
    free(p);
}

static const char *mem_knames[MEM_KINDS] = {
    "other", "tokens", "ast+types", "ir", "mir", "asm text"
};

/* the model runs out of memory on the 32 MiB heap; what is live then, and for how big a request? */
static void mem_oom(size_t sz)
{
    fprintf(stderr, "oom: request %llu, live %llu (peak %llu):", (unsigned long long)sz,
            mem_live_total, mem_peak);
    for (int k = 0; k < MEM_KINDS; k++)
        if (mem_live[k])
            fprintf(stderr, " %s %llu", mem_knames[k], mem_live[k]);
    fprintf(stderr, "\n");
}

unsigned long long mem_live_bytes(int kind) { return mem_live[kind]; } /* no (size_t) cast: B32P4's size_t is 32 bits */

void mem_dump(const char *when) /* --mem-stats: the live bytes per kind at a point */
{
    if (!mem_stats_on)
        return;
    fprintf(stderr, "dump %s: total %llu", when, mem_live_total); /* %llu of the 64-bit counters as-is */
    for (int k = 0; k < MEM_KINDS; k++)
        if (mem_live[k])
            fprintf(stderr, " %s %llu", mem_knames[k], mem_live[k]);
    fprintf(stderr, "\n");
}

void mem_report(void)
{
#ifdef __B32P4__
    /* on the model the peak comes from libc's own counters, no table */
    unsigned long live, peak, high;
    __b32_heap_stats(&live, &peak, &high);
    fprintf(stderr, "peak %lu bytes\n", peak);
    fprintf(stderr, "high-water %lu bytes\n", high);
    return;
#else
    fprintf(stderr, "peak %llu bytes\n", mem_peak);
    for (int k = 0; k < MEM_KINDS; k++)
        fprintf(stderr, "%s: %llu bytes allocated, %llu live at peak, %llu live at exit\n",
                mem_knames[k], mem_alloced[k], m_at[k], mem_live[k]);
    fprintf(stderr, "live at exit: %llu bytes\n", mem_live_total);
#endif
}

int nest_depth; /* the parser's nesting depth */

/* nesting beyond NEST_LIMIT is an error, not a crash. C99 5.2.4.1 asks
 * for 63 levels of parentheses and 127 of blocks; 256 is over both, and one
 * level of the parser takes far less stack on b32 (whose frames live in SDRAM)
 * than 256 levels could take here. The limit is 288: it counts every nesting
 * kind together, and a function body's own block is one level, so 256 levels
 * of casts, conditions or structs need 257. */
#define NEST_LIMIT 288
void nest_push(const Token *tok, const char *what) {
    if (++nest_depth > NEST_LIMIT)
        error_at(tok, "%s nests more than %d deep", what, NEST_LIMIT);
}

void error_at(const Token *tok, const char *fmt, ...) {
    fprintf(stderr, "%s:%d:%d: error: ", tok->file, tok->line, tok->col);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    exit(1);
}

void fatal(const char *fmt, ...) {
    fprintf(stderr, "b32cc: error: ");
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    exit(1);
}

void *xcalloc(size_t n, size_t size) { return mem_calloc(n, size); }

void *xmalloc(size_t size) { return mem_malloc(size); }

char *xstrndup(const char *s, size_t n) {
    char *p = mem_malloc(n + 1);
    memcpy(p, s, n);
    p[n] = 0;
    return p;
}

/* b32cc formats with %d (optional zero or space width), %s and %% are
 * built by two hand walks -- vsnprintf twice costs far more on the model;
 * any other conversion is a bug in the caller. fmt_spec skips the flags. */
static char fmt_spec(const char **pp, int *zero, int *wd) {
    const char *p = *pp + 1;
    *zero = 0;
    if (*p == '0') {
        *zero = 1;
        p++;
    }
    while (*p >= '0' && *p <= '9')
        *wd = *wd * 10 + *p++ - '0';
    *pp = p;
    return *p;
}

char *format(const char *fmt, ...) {
    va_list ap, ap2;
    va_start(ap, fmt);
    size_t n = 0;
    for (const char *p = fmt; *p;) {
        if (*p != '%') {
            n++;
            p++;
            continue;
        }
        if (p[1] == '%') {
            n += 2;
            p += 2;
            continue;
        }
        int zero, wd = 0;
        char c = fmt_spec(&p, &zero, &wd);
        if (c == 'd') {
            int v = va_arg(ap, int);
            unsigned u = v < 0 ? (unsigned)0 - (unsigned)v : (unsigned)v;
            size_t d = (size_t)(v < 0) + 1;
            for (; u; u /= 10)
                d++;
            n += d > (size_t)wd ? d : (size_t)wd;
        } else if (c == 's') {
            const char *s0 = va_arg(ap, const char *); /* a NULL tag prints as "(null)" */
            n += strlen(s0 ? s0 : "(null)");
        }
        else
            fatal("format: only %d and %s");
        p++;
    }
    va_end(ap);
    char *s = mem_malloc(n + 1);
    char *w = s;
    va_start(ap2, fmt);
    for (const char *p = fmt; *p;) {
        if (*p != '%') {
            *w++ = *p++;
            continue;
        }
        if (p[1] == '%') {
            *w++ = '%';
            p += 2;
            continue;
        }
        int zero, wd = 0;
        char c = fmt_spec(&p, &zero, &wd);
        if (c == 'd') {
            int v = va_arg(ap2, int);
            unsigned uv; /* negate as unsigned; -INT_MIN overflows */
            if (v < 0) {
                *w++ = '-';
                uv = 0u - (unsigned)v;
            } else
                uv = (unsigned)v;
            char tmp[12]; /* holds at most the 11 chars of -2147483648 */
            int k = 0;
            do {
                tmp[k++] = (char)('0' + uv % 10);
                uv /= 10;
            } while (uv);
            /* padding goes straight to w, only up to the field
             * width; a wide field would overflow tmp[12] otherwise */
            for (int j = k; j < wd; j++)
                *w++ = zero ? '0' : ' ';
            while (k)
                *w++ = tmp[--k];
        } else if (c == 's') {
            const char *st = va_arg(ap2, const char *);
            if (!st) /* a NULL tag (anonymous struct) prints as "(null)" */
                st = "(null)";
            size_t m = strlen(st);
            memcpy(w, st, m);
            w += m;
        } else
            fatal("format: only %d and %s");
        p++;
    }
    va_end(ap2);
    *w = 0;
    return s;
}
