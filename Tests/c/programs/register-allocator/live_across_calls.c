/* values live across calls; calls nested as arguments; six arguments (two on the stack) */
#include <stdio.h>

static int calls;

static int six(int a, int b, int c, int d, int e, int f)
{
    calls++;
    return a * 1 + b * 3 + c * 5 + d * 7 + e * 11 + f * 13;
}

static int two(int a, int b) { calls++; return a * 31 - b; }

static unsigned mix(unsigned x) { calls++; return (x ^ (x >> 7)) * 2654435761u; }

int main(void)
{
    int x = 5, y = 9, z = -3, w = 100;
    int r1 = six(x, y, z, w, two(x, y), two(z, two(w, x)));
    int u = x + y * z;              /* live across the next calls */
    unsigned v = mix((unsigned)u);
    int r2 = six(two(r1, u), six(1, 2, 3, 4, 5, 6), u, (int)(v & 0xffff), x - w, two(two(1, 2), two(3, 4)));
    int r3 = two(six(r1, r2, u, x, y, z), six(r2, r1, z, y, x, u)) + u + x + y + z + w;
    printf("%d %d %d %u %d %d calls=%d\n", r1, r2, r3, v, u, x + y + z + w, calls);
    return (r1 ^ r2 ^ r3) & 0x7f;
}
