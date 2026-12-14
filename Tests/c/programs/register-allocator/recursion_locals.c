/* recursion with many locals: the callee-saved registers and the frame */
#include <stdio.h>

static int depth_max;

static int walk(int n, int a, int b, int c)
{
    int x = a + n, y = b ^ n, z = c - n, w = a * b + c;
    int s;
    if (n > depth_max)
        depth_max = n;
    if (n == 0)
        return x + y + z + w;
    s = walk(n - 1, y, z, x) + walk(n / 2, z, x, y);
    return s + x - y + z * 2 - w;
}

static unsigned ack(unsigned m, unsigned n)
{
    if (m == 0)
        return n + 1;
    if (n == 0)
        return ack(m - 1, 1);
    return ack(m - 1, ack(m, n - 1));
}

int main(void)
{
    int r = walk(12, 1, 2, 3);
    unsigned a = ack(2, 5);
    printf("%d %u %d\n", r, a, depth_max);
    return (r ^ (int)a) & 0x7f;
}
