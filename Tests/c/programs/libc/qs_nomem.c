#include <stdio.h>
#include <stdlib.h>
#define N 20000
#define NB 40000
static int v[N];
static void *blk[NB];
static int cmp(const void *a, const void *b) {
    int x = *(const int *)a, y = *(const int *)b;
    return x < y ? -1 : x > y;
}
int main(void) {
    int i, bad = 0, nb = 0;
    while (nb < NB && (blk[nb] = malloc(1024)) != NULL)
        nb++;
    for (i = 0; i < N; i++) v[i] = N - i;
    qsort(v, N, sizeof v[0], cmp);
    for (i = 1; i < N; i++) if (v[i - 1] > v[i]) bad++;
    printf("unsorted pairs %d\n", bad);
    for (i = 0; i < nb; i++) free(blk[i]);
    return 0;
}
