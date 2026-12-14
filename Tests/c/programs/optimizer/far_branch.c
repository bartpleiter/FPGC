/* conditional branches over more than 8,000 instructions, which a
 * branch can't reach (32 KiB): the far forms, a skip over a jump. An if whose
 * long side is the next block, and a do-while whose long body is behind it. */
#include <stdio.h>

#define R10(s) s s s s s s s s s s
#define R1000(s) R10(R10(R10(s)))
#define STEP a = a * 3u + (b ^ 7u); b += a >> 3;

static unsigned far_if(unsigned a, unsigned b)
{
    if ((a ^ b) & 1u) {
        R1000(STEP) R1000(STEP)
    }
    return a ^ b;
}

static unsigned far_loop(unsigned a, unsigned b, int n)
{
    int i = 0;
    do {
        R1000(STEP) R1000(STEP)
        i++;
    } while (i < n);
    return a + b;
}

int main(void)
{
    unsigned x = 1u;
    for (int i = 0; i < 20; i++)
        x = far_if(x, (unsigned)i);
    printf("%u\n", x);
    printf("%u\n", far_loop(5u, 9u, 7));
    return 0;
}
