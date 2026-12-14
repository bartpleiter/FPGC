#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "inc/pr.h"
struct node { int v; struct node *next; };
int main(void) {
    char *p = malloc(100), *q = malloc(100), *z0 = malloc(0), *z1 = malloc(0);
    int *c;
    struct node *head = NULL, *n;
    int i, ok = 1;
    long sum = 0;
    pr(p != NULL); pr(q != NULL); pr(p + 100 <= q || q + 100 <= p); pr((uintptr_t)p % 8 == 0); pr((uintptr_t)q % 8 == 0); nl();
    pr(z0 != NULL); pr(z1 != NULL); pr(z0 != z1); free(z0); free(z1); free(NULL); nl();
    memset(p, 'p', 100); memset(q, 'q', 100);
    for (i = 0; i < 100; i++) ok &= p[i] == 'p' && q[i] == 'q';
    pr(ok); free(p); free(q); nl();
    c = calloc(50, sizeof *c); ok = c != NULL;
    for (i = 0; i < 50; i++) ok &= c[i] == 0;
    pr(ok); free(c); nl();
    pr(calloc((size_t)-1 / 2 + 2, 2) == NULL); pr(malloc((size_t)-1 - 4) == NULL); nl();
    for (i = 0; i < 1000; i++) { n = malloc(sizeof *n); n->v = i; n->next = head; head = n; }
    for (n = head; n; n = n->next) sum += n->v;
    pr(sum); nl();
    while (head) { n = head->next; free(head); head = n; }
    for (i = 1; i <= 300; i++) { char *b = malloc((size_t)i * 7); b[0] = (char)i; b[i * 7 - 1] = (char)i; ok &= ((uintptr_t)b % 8 == 0); free(b); }
    pr(ok); nl();
    return 0;
}
