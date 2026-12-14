#include <stdio.h>
#include <stdlib.h>
#include "inc/pr.h"
/* Only what C99 fixes: the range, and the same sequence again after the same seed. */
int main(void) {
    int a[50], i, ok = 1, r, differ = 0;
    srand(5);
    for (i = 0; i < 50; i++) { a[i] = rand(); ok &= a[i] >= 0 && a[i] <= RAND_MAX; }
    srand(5);
    for (i = 0; i < 50; i++) ok &= rand() == a[i];
    srand(6); r = rand(); srand(5); differ = r != rand();
    pr(ok); pr(differ); pr(RAND_MAX >= 32767); nl();
    return 0;
}
