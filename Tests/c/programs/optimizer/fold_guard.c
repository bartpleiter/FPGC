/* constants that reach operations only through locals (folded after mem2reg): every operator
 * at its edges; a division by zero, INT_MIN / -1 and shifts by 32 or more in branches never taken
 * (folding must leave them, not compute them); branches on constants; extensions of constants */
#include <stdio.h>
#include <limits.h>

static int flag(int k) { return k > 100; }

int main(void)
{
    int zero = 0, one = 1, m1 = -1, big = INT_MAX, min = INT_MIN, sh = 33, five = 5, seven = 7;
    unsigned u = 0xfffffff0u, us = 3u, uz = 0u;
    int r = 0;
    unsigned ur = 0;
    if (flag(five)) {
        r = seven / zero;
        r += min / m1;
        r += min % m1;
        r += seven << sh;
        ur = u >> sh;
        ur += u / uz;
        ur += u % uz;
    }
    printf("%d %u\n", r, ur);
    printf("%d %d %d %d\n", seven / m1, -seven / 2, -seven % 2, seven % -2);
    printf("%u %u %u\n", u / us, u % us, (unsigned)(u * us));
    printf("%d %d %d\n", big + 0, min - 0, (int)((unsigned)big + (unsigned)one));
    printf("%d %u %d\n", m1 >> 4, (unsigned)m1 >> 28, min >> 31);
    printf("%d %d %d %d\n", m1 < one, (unsigned)m1 < (unsigned)one, min <= m1, u <= us);
    printf("%d %d %d\n", (signed char)(seven * 40), (unsigned char)(seven * 40), (short)(big));
    printf("%u\n", (unsigned)(((unsigned long long)u * (unsigned long long)u) >> 32));
    printf("%d %d %d %d\n", five * 1, 1 * five, five & 0, five | 0);
    printf("%d %d\n", ~five, -five);
    if (zero)
        printf("never\n");
    else
        printf("zero is false\n");
    if (one && !zero)
        printf("one is true\n");
    return 0;
}
