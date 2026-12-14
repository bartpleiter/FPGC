/* locals mem2reg must leave in memory next to ones it promotes: an address taken, an array,
 * a struct copied whole, a union read in another size, volatile locals; and ones it promotes:
 * a struct of two ints used by its members, 64-bit locals (two words) in loops */
#include <stdio.h>

struct pt { int x, y; };
union wd { unsigned w; unsigned char b[4]; };

static void bump(int *p) { *p += 3; }

static int taken(int n)
{
    int a = n, b = 2 * n;
    int *p = &a;
    bump(&b);
    *p += b;
    bump(p);
    return a * 10 + b;
}

static int array_local(int n)
{
    int t[5];
    int i, s = 0;
    for (i = 0; i < 5; i++)
        t[i] = i * n;
    for (i = 0; i < 5; i++)
        s = s * 3 + t[4 - i];
    return s;
}

static int structs(int n)
{
    struct pt a, b;
    int i;
    a.x = n;
    a.y = 1;
    for (i = 0; i < 4; i++) {
        a.x += a.y;
        a.y = a.x - a.y * 2;
    }
    b = a;
    b.x += 100;
    return a.x * 7 + a.y + b.x;
}

static unsigned unions(unsigned v)
{
    union wd u;
    u.w = v;
    return u.w + u.b[0] + u.b[3];
}

static int volatiles(int n)
{
    volatile int v = 0;
    int i;
    for (i = 0; i < n; i++)
        v = v + i;
    return v;
}

static unsigned long long wide(int n)
{
    unsigned long long a = 1, b = 0x100000000ull;
    long long s = -5;
    int i;
    for (i = 0; i < n; i++) {
        a = a * 3 + b;
        b ^= a >> 7;
        s -= (long long)(a & 0xffff);
    }
    return a + b + (unsigned long long)s;
}

int main(void)
{
    int i;
    for (i = 1; i < 6; i++)
        printf("%d %d %d %u %d %llu\n", taken(i), array_local(i), structs(i), unions(0x01020304u * (unsigned)i),
               volatiles(i * 3), wide(i * 4));
    return 0;
}
