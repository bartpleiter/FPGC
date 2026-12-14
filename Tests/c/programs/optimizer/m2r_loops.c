/* scalar locals in loops (mem2reg's phis): nested loops, break and continue, a swap through a
 * temporary (phis reading each other), a value kept from an earlier iteration (the lost copy),
 * parameters written, values live across calls, a loop entered by goto (an irreducible flow) */
#include <stdio.h>

static unsigned mix(unsigned h, unsigned v) { return (h ^ v) * 16777619u; }

static int swaps(int n)
{
    int a = 1, b = 2, c = 3, t;
    while (n-- > 0) {
        t = a;
        a = b;
        b = c;
        c = t + (n & 1);
    }
    return a * 100 + b * 10 + c;
}

static int lost_copy(int n)
{
    int x = 5, y = 0;
    do {
        y = x;
        x = x * 3 + 1;
    } while (x < n);
    return y;
}

static unsigned nested(int n, int m)
{
    unsigned h = 2166136261u;
    int i, j, k = 0;
    for (i = 0; i < n; i++) {
        if (i == 3)
            continue;
        for (j = i; j < m; j += 2) {
            if (j > 13)
                break;
            k += j;
            h = mix(h, (unsigned)(k + i));
        }
        k -= i;
    }
    return h ^ (unsigned)k;
}

static int params(int a, int b, int c)
{
    while (a < 100) {
        a = a * 2 + b;
        b = b + c;
        c = c - 1;
        if (c < 0)
            c = 7;
    }
    return a + b + c;
}

static int across_calls(int n)
{
    int s = 0, p = 1, q = 2;
    int i;
    for (i = 0; i < n; i++) {
        s += (int)(mix((unsigned)p, (unsigned)q) & 0xff);
        p = q + i;
        q = p ^ s;
    }
    return s + p + q;
}

static int irreducible(int n)
{
    int a = 0, b = 1;
    if (n & 1)
        goto inside;
top:
    a += b;
inside:
    b += 2;
    if (a + b < n * 10)
        goto top;
    return a * 1000 + b;
}

int main(void)
{
    int i;
    for (i = 0; i < 6; i++)
        printf("%d %d %u %d %d %d\n", swaps(i * 3), lost_copy(i * 40), nested(i + 4, 9 + i),
               params(i, i + 1, i + 2), across_calls(i * 5), irreducible(i + 1));
    return 0;
}
