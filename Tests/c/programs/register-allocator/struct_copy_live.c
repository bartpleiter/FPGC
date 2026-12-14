/* struct copies, zeroing and struct returns while scalar values are live */
#include <stdio.h>

struct big { int v[9]; char tag[7]; };
struct pt { int x, y; };

static struct big make(int seed)
{
    struct big b = { { 0 }, "abc" };
    int i;
    for (i = 0; i < 9; i++)
        b.v[i] = seed * (i + 1) - i;
    b.tag[3] = (char)('a' + seed % 26);
    return b;
}

static struct pt add(struct pt a, struct pt b) { struct pt r = { a.x + b.x, a.y + b.y }; return r; }

int main(void)
{
    int keep1 = 17, keep2 = -4, keep3 = 99;
    struct big a = make(3), b;
    struct pt p = { 1, 2 }, q = { 10, 20 }, s;
    int i, sum = 0;
    b = a;                          /* a copy with values live */
    b.v[4] += keep1;
    s = add(p, add(q, p));
    a = make(keep3 % 7);
    for (i = 0; i < 9; i++)
        sum += a.v[i] * 3 + b.v[i] - keep2;
    {
        struct big z = { { 0 } };
        sum += z.v[8] + z.tag[0];
    }
    printf("%d %d %d %s %s %d %d %d\n", sum, s.x, s.y, a.tag, b.tag, keep1, keep2, keep3);
    return sum & 0x7f;
}
