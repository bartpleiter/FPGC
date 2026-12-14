#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "inc/pr.h"
struct rec { int key; char name[8]; };
static int cmp_int(const void *a, const void *b) { int x = *(const int *)a, y = *(const int *)b; return (x > y) - (x < y); }
static int cmp_desc(const void *a, const void *b) { return cmp_int(b, a); }
static int cmp_rec(const void *a, const void *b) { return cmp_int(&((const struct rec *)a)->key, &((const struct rec *)b)->key); }
static int cmp_str(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
int main(void) {
    int a[100], i, ok = 1, k, *f;
    struct rec r[6] = { { 5, "five" }, { -1, "minus" }, { 3, "three" }, { 100, "hundred" }, { 0, "zero" }, { 4, "four" } };
    char *w[] = { "pear", "apple", "fig", "banana", "kiwi", "cherry", "date" };
    unsigned long x = 12345;
    for (i = 0; i < 100; i++) { x = x * 1103515245 + 12345; a[i] = (int)((x >> 8) % 100000) * ((x >> 3) & 1 ? 1 : -1) * 100 + i; }
    qsort(a, 100, sizeof a[0], cmp_int);
    for (i = 1; i < 100; i++) ok &= a[i - 1] < a[i];
    pr(ok); pr(a[0]); pr(a[50]); pr(a[99]); nl();
    for (i = 0; i < 100; i += 7) { k = a[i]; f = bsearch(&k, a, 100, sizeof a[0], cmp_int); ok &= f == &a[i]; }
    k = a[3] + 1; pr(ok); pr(bsearch(&k, a, 100, sizeof a[0], cmp_int) == NULL); k = 0; pr(bsearch(&k, a, 0, sizeof a[0], cmp_int) == NULL); nl();
    qsort(a, 100, sizeof a[0], cmp_desc); pr(a[0] > a[99]); nl();
    qsort(r, 6, sizeof r[0], cmp_rec); for (i = 0; i < 6; i++) prs(r[i].name); nl();
    qsort(w, 7, sizeof w[0], cmp_str); for (i = 0; i < 7; i++) prs(w[i]); nl();
    qsort(a, 1, sizeof a[0], cmp_int); qsort(a, 0, sizeof a[0], cmp_int); pr(1); nl();
    return 0;
}
