/* a static local array named in another static local's initializer (md4c.c's FOLD_MAP_LIST, its
   FOLD_MAP_1 arrays in md_get_unicode_fold_info): b32cc emits the reference under the source name */
#include <stdio.h>
static int sink(const unsigned *p, unsigned n)
{
    unsigned i, s = 0;
    for (i = 0; i < n; i++) s += p[i];
    return (int)s;
}
int main(void)
{
    static const unsigned A[] = {1, 2, 3};
    static const struct { const unsigned *map; unsigned n; } L[] = { { A, 3 } };
    printf("%d\n", sink(L[0].map, L[0].n));
    return 0;
}
