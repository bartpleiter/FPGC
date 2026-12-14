/* dead code that is not dead: calls with unused results, stores through pointers and to
 * globals, volatile reads unused, a loop with no result but side effects; and real dead code */
#include <stdio.h>

int counter;
volatile int vg = 7;

static int tick(int k)
{
    counter += k;
    return counter;
}

static void store_through(int *p, int v)
{
    int unused = v * 3 + 1;
    (void)unused;
    *p = v;
}

int main(void)
{
    int x = 0, i, dead1, dead2;
    tick(5);
    (void)tick(6);
    dead1 = tick(7) * 2;
    for (i = 0; i < 4; i++)
        store_through(&x, x + i);
    dead2 = x * 100 + i;
    (void)vg;
    i = vg;
    (void)dead1;
    (void)dead2;
    printf("%d %d %d\n", counter, x, i);
    return 0;
}
