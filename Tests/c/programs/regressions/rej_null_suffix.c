#include <stdio.h>
int main(void) {
    int *p1 = 0L;        /* integer constant of type long with value 0 (6.3.2.3p3) */
    int *p2 = 0u;
    int *p3 = 0ULL;
    int *q;
    q = 0L;              /* in assignment too */
    printf("%d %d %d %d\n", p1 == 0, p2 == 0, p3 == 0, q == 0);
    return 0;
}
