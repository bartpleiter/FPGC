/* malloc.c: the SDRAM heap (0x01000000..0x03000000). 16-byte header + payload of a multiple of 16, so nothing walks the heap: b+0 payload size, bit 0 free, bit 1 predecessor free (b+12 its stride), b+4 next free block, b+8 previous free block (0 when it heads its list), so unlinking is O(1). Small payloads get per-size lists; bigger blocks split the first that fits. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define HEAP_START ((uintptr_t)0x01000000UL)
#define HEAP_END ((uintptr_t)0x03000000UL) /* the RAM disk starts here */
#define FL_FREE 1U
#define FL_PREV 2U
#define NC 64 /* small size classes: payloads 16..1024 in steps of 16 */
#define SMALL_MAX (NC * 16)

static uintptr_t small_head[NC];
static uintptr_t big_head; /* free blocks with payload > SMALL_MAX, in address order */
static int heap_inited;

/* the counters for --mem-stats on the model, where the compiler cannot
 * afford a table of live blocks: live_bytes is the payload bytes in use, headers
 * included; live_peak their high-water mark; heap_high the end of the highest
 * block ever handed out, from the heap's start. __b32_heap_stats returns them
 * (declared in libc/include/stdlib.h). */
static unsigned long live_bytes, live_peak, heap_high;

void __b32_heap_stats(unsigned long *live, unsigned long *peak, unsigned long *high)
{
    *live = live_bytes;
    *peak = live_peak;
    *high = heap_high ? heap_high - HEAP_START : 0;
}

/* hand_out() is inlined into its two callers below: b32cc never inlines
   static functions, and the call+ABI prologue cost more than the body. */

extern void __b32_exit(int);
#ifdef MALLOC_CHECK
#include <stdio.h>
static int oom_reported; /* the heap check prints once, at the first NULL */
static void heap_report(size_t req) {
    uintptr_t b = HEAP_START, run = 0, best = 0;
    unsigned long tot = 0, bigtot = 0, cls[NC], live_s = 0, live_b = 0, nf = 0, nls = 0, nlb = 0;
    int i;
    if (oom_reported)
        return;
    oom_reported = 1;
    for (i = 0; i < NC; i++)
        cls[i] = 0;
    while (b < HEAP_END) { /* walk the block headers (diagnostic only) */
        unsigned w = *(unsigned int *)b;
        uintptr_t sz = w & ~3U;
        if (w & FL_FREE) {
            tot += 16 + sz;
            nf++;
            run += 16 + sz;
            if (run > best)
                best = run;
            if (sz <= SMALL_MAX)
                cls[(sz >> 4) - 1] += 16 + sz;
            else
                bigtot += 16 + sz;
        } else {
            run = 0;
            if (sz <= SMALL_MAX) {
                live_s += 16 + sz;
                nls++;
            } else {
                live_b += 16 + sz;
                nlb++;
            }
        }
        b += 16 + sz;
    }
    printf("b32 OOM: request %u free %lu largest run %lu big-list %lu live small %lu (%lu) big %lu (%lu)\n",
           (unsigned)req, tot, best, bigtot, live_s, nls, live_b, nlb);
    printf("b32 blocks: free %lu\n", nf);
    for (i = 0; i < NC; i++)
        if (cls[i])
            printf("b32 class %d (%u B): %lu\n", i + 1, (unsigned)((i + 1) * 16), cls[i]);
}
#else
#define heap_report(n) ((void)0)
#endif
static void heap_init(void) {
    heap_inited = 1;
    *(unsigned int *)HEAP_START =
        (unsigned int)(HEAP_END - HEAP_START - 16) | FL_FREE; /* it is on the big list */
    *(uintptr_t *)(HEAP_START + 4) = 0; /* no next */
    *(uintptr_t *)(HEAP_START + 8) = 0; /* no previous: it heads the big list */
    big_head = HEAP_START;
}
/* a free block leaves its list through its own back pointer */
static unsigned long smask0, smask1; /* a bit per small class while its list is non-empty */
#define SBIT_SET(i) do { if ((i) < 32) smask0 |= 1UL << (i); else smask1 |= 1UL << ((i) - 32); } while (0)
#define SBIT_CLR(i) do { if ((i) < 32) smask0 &= ~(1UL << (i)); else smask1 &= ~(1UL << ((i) - 32)); } while (0)

static void list_unlink(uintptr_t b, uintptr_t sz) {
    uintptr_t nx = *(uintptr_t *)(b + 4);
    uintptr_t pv = *(uintptr_t *)(b + 8);
    if (pv)
        *(uintptr_t *)(pv + 4) = nx;
    else if (sz > SMALL_MAX)
        big_head = nx;
    else {
        small_head[(sz >> 4) - 1] = nx;
        if (!nx) SBIT_CLR((sz >> 4) - 1);
    }
    if (nx)
        *(uintptr_t *)(nx + 8) = pv;
}

/* b joins the head of its class's list, or its place in the big list's address order */
static void list_insert(uintptr_t b, uintptr_t sz) {
    uintptr_t *slot;
    uintptr_t hd, last;
    if (sz > SMALL_MAX) {
        slot = &big_head;
        /* two single compares, not one &&: the combined form costs a
           five-instruction boolean dance; the walk carries only the
           slot, and last is derived once at the end */
        for (;;) {
            hd = *slot;
            if (hd == 0)
                break;
            if (hd >= b)
                break;
            slot = (uintptr_t *)(hd + 4);
        }
        last = (slot == &big_head) ? 0 : (uintptr_t)slot - 4;
    } else {
        slot = &small_head[(sz >> 4) - 1];
        last = 0;
        hd = *slot;
        SBIT_SET((sz >> 4) - 1);
    }
    *(uintptr_t *)(b + 4) = hd;
    *(uintptr_t *)(b + 8) = last; /* the node before the spot, or 0 at the head */
    if (hd)
        *(uintptr_t *)(hd + 8) = b;
    *slot = b;
}

/* b takes the place hp..hn held in the big list: no walk */
static void list_splice(uintptr_t b, uintptr_t hp, uintptr_t hn) {
    *(uintptr_t *)(b + 4) = hn;
    *(uintptr_t *)(b + 8) = hp;
    if (hp)
        *(uintptr_t *)(hp + 4) = b;
    else
        big_head = b;
    if (hn)
        *(uintptr_t *)(hn + 8) = b;
}

/* list_pop() is inlined into malloc's small path below (b32cc never inlines). */

void *malloc(size_t n) {
    uintptr_t b, need, sz;
    if (!heap_inited)
        heap_init();
    if (n > (size_t)(HEAP_END - HEAP_START - 16))
        return NULL; /* before the rounding below: huge n would wrap to a small need */
    need = (n + 15) & ~(size_t)15;
    if (!need)
        need = 16;
    if (need <= SMALL_MAX) {
        int ci = (int)((need >> 4) - 1); unsigned long m = ci < 32 ? smask0 >> ci : smask1 >> (ci - 32);
        int base = ci;
        if (!m && ci < 32)
            m = smask1, base = 32; /* the low half is empty above ci: try the high */
        if (m) {
            int k = 0;
            while (!(m & 1))
                m >>= 1, k++;
            uintptr_t *p = small_head + base + k;
            uintptr_t rsz, nx;
            b = *p;
            nx = *(uintptr_t *)(b + 4); /* list_pop, inlined */
            *p = nx;
            if (nx)
                *(uintptr_t *)(nx + 8) = 0;
            else
                SBIT_CLR(base + k);
            sz = *(unsigned int *)b & ~3U;
            if (sz - need >= 32) { /* split: the remainder goes back to its class */
                uintptr_t rn;
                rsz = sz - need - 16;
                *(unsigned int *)b = (unsigned int)need | (*(unsigned int *)b & FL_PREV);
                *(unsigned int *)(b + 16 + need) = (unsigned int)rsz | FL_FREE;
                list_insert(b + 16 + need, rsz);
                rn = b + 16 + need + 16 + rsz; /* the block after the remainder: its predecessor is free */
                if (rn < HEAP_END) {
                    *(unsigned int *)rn |= FL_PREV;
                    *(uintptr_t *)(rn + 12) = 16 + rsz;
                }
                sz = need;
            } else
                *(unsigned int *)b &= ~FL_FREE; /* the whole payload is taken */
            b = b + 16 + sz; /* the next block no longer has a free predecessor */
            if (b < HEAP_END)
                *(unsigned int *)b &= ~FL_PREV;
            {
                unsigned long lb = live_bytes + 16 + sz;
                live_bytes = lb;
                if (lb > live_peak)
                    live_peak = lb;
                if (b > heap_high) /* heap_high holds an address; stats offsets it */
                    heap_high = b;
                return (void *)(b - sz);
            }
        }
    }
    {
        uintptr_t *slot = &big_head, hd, nx, pv; /* the walk steps through the
            link fields, so the unlink is one store */
        uintptr_t sz;
        /* the two tests stay separate single compares: a combined && condition
           compiles to a five-instruction boolean dance */
        for (;;) {
            hd = *slot;
            if (hd == 0)
                break;
            if (*(unsigned int *)hd >= need) /* sizes and need are multiples of
                16, so the two flag bits (<=3) cannot flip the compare */
                break;
            slot = (uintptr_t *)(hd + 4);
        }
        b = hd;
        if (!b) {
            heap_report(need);
            return NULL;
        }
        sz = *(unsigned int *)b & ~3U;
        nx = *(uintptr_t *)(b + 4); /* the block leaves the list; its slot takes nx */
        pv = (slot == &big_head) ? 0 : (uintptr_t)slot - 4;
        *slot = nx;
        if (nx)
            *(uintptr_t *)(nx + 8) = pv;
        if (sz - need >= 32) { /* split: the payload takes need, the rest stays free */
            uintptr_t r = b + 16 + need; /* the remainder's start */
            sz -= need + 16; /* the remainder's payload */
            *(unsigned int *)b = (unsigned int)need | (*(unsigned int *)b & FL_PREV);
            *(unsigned int *)r = (unsigned int)sz | FL_FREE;
            r = r + 16 + sz;
            if (r < HEAP_END) { /* the block after the remainder: its predecessor is free */
                *(unsigned int *)r |= FL_PREV;
                *(uintptr_t *)(r + 12) = 16 + sz;
            }
            if (sz > SMALL_MAX) /* the remainder fits where the taken block sat:
                                   pv < b < remainder < nx (need <= sz - 32), so
                                   splice instead of walking */
                list_splice(b + 16 + need, pv, nx);
            else
                list_insert(b + 16 + need, sz);
        } else {
            *(unsigned int *)b &= ~FL_FREE;
            need = sz; /* the whole payload is taken, not just need */
        }
        b = b + 16 + need; /* the end of the payload that was taken */
        if (b < HEAP_END)
            *(unsigned int *)b &= ~FL_PREV;
        {
            unsigned long lb = live_bytes + 16 + need;
            live_bytes = lb;
            if (lb > live_peak)
                live_peak = lb;
            if (b > heap_high)
                heap_high = b;
            return (void *)(b - need);
        }
    }
}

void *calloc(size_t n, size_t size) {
    unsigned *w, *base;
    unsigned char *c;
    size_t total, i;
    unsigned nw;
    if (n && size > ((size_t)-1) / n)
        return NULL;
    total = n * size;
    w = (unsigned *)malloc(total);
    if (!w)
        return NULL;
    base = w;
    /* zero words at a time, four per pass: the loop's add and test amortize
       over more stores */
    nw = (unsigned)(total >> 2);
    while (nw >= 16) {
        nw -= 16;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
    }
    while (nw >= 8) {
        nw -= 8;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
    }
    while (nw >= 4) {
        nw -= 4;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
        *w++ = 0;
    }
    for (; nw; nw--)
        *w++ = 0;
    c = (unsigned char *)w;
    for (i = total & 3; i; i--)
        *c++ = 0;
    return base;
}

void *realloc(void *p, size_t n) {
    void *q;
    uintptr_t b, sz;
    size_t cp, want;
    if (!p)
        return malloc(n);
    if (n == 0) {
        free(p);
        return NULL;
    }
    b = (uintptr_t)p - 16;
    sz = *(unsigned int *)b & ~3U;
    if (n > ~(size_t)15)
        want = (size_t)-1; /* rounding n up would overflow: nothing fits, p stays */
    else
        want = (n + 15) & ~(size_t)15;
    if (sz >= want)
        return p;
    q = malloc(n);
    if (!q)
        return NULL;
    cp = sz < n ? sz : n;
    memcpy(q, p, cp);
    free(p);
    return q;
}

void free(void *p) {
    uintptr_t b, nb, sz, hp = 0, hn = 0, q = 0;
    int have = 0, qsz = 0;
    if (!p)
        return;
    if (!heap_inited)
        heap_init();
    b = (uintptr_t)p - 16;
    if (b < HEAP_START || b >= HEAP_END)
        __b32_exit(140); /* not a heap pointer: a bug in the caller */
    sz = *(unsigned int *)b;
    if (sz & FL_FREE)
        __b32_exit(141); /* freed twice */
    /* the prev test reads the same load as the size: masking sz first would
       force a second one */
    if (sz & FL_PREV) {
        q = b - *(uintptr_t *)(b + 12);
        qsz = *(unsigned int *)q & ~3U;
    }
    sz &= ~3U;
    live_bytes -= 16 + sz; /* before the merge: the absorbed neighbours were free */
    nb = b + 16 + sz;
    /* The merged block reuses a freed neighbour's old list spot: nothing between
       the neighbour and the merged block can be free, so that spot is the one
       the sorted walk would pick (only big-list spots count, sz stays big). */
    if (nb < HEAP_END && (*(unsigned int *)nb & FL_FREE)) { /* merge the next */
        uintptr_t nsz = *(unsigned int *)nb & ~3U;
        if (q && qsz > SMALL_MAX) { /* the merged block starts at q: unlink nb
                                       first, then q's links are final */
            list_unlink(nb, nsz);
            sz += 16 + nsz;
            hp = *(uintptr_t *)(q + 8);
            hn = *(uintptr_t *)(q + 4);
            list_unlink(q, qsz);
            b = q;
            sz += 16 + qsz;
            have = 1;
        } else if (nsz > SMALL_MAX) { /* the merged block ends where nb ended:
                                         nb's spot is the walk's spot; q (if any)
                                         is on a small list and cannot touch nb */
            hp = *(uintptr_t *)(nb + 8);
            hn = *(uintptr_t *)(nb + 4);
            have = 1;
            list_unlink(nb, nsz);
            sz += 16 + nsz;
            if (q) {
                list_unlink(q, qsz);
                b = q;
                sz += 16 + qsz;
            }
        } else {
            list_unlink(nb, nsz);
            sz += 16 + nsz;
            if (q) {
                list_unlink(q, qsz);
                b = q;
                sz += 16 + qsz;
            }
        }
    } else if (q) { /* merge the previous */
        if (qsz > SMALL_MAX) {
            hp = *(uintptr_t *)(q + 8);
            hn = *(uintptr_t *)(q + 4);
            have = 1;
        }
        list_unlink(q, qsz);
        b = q;
        sz += 16 + qsz; /* the previous header is absorbed */
    }
    /* keep the merged block's own free-predecessor bit (the merge may have moved the start) */
    *(unsigned int *)b = sz | FL_FREE | (*(unsigned int *)b & FL_PREV);
    nb = b + 16 + sz;
    if (nb < HEAP_END) { /* the next block now has a free predecessor */
        *(unsigned int *)nb |= FL_PREV;
        *(uintptr_t *)(nb + 12) = 16 + sz;
    }
    if (have)
        list_splice(b, hp, hn);
    else
        list_insert(b, sz);
}