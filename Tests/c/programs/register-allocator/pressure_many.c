/* many values live at once, more than the registers; combined after a loop */
#include <stdio.h>

int main(void)
{
    unsigned a = 1, b = 2, c = 3, d = 4, e = 5, f = 6, g = 7, h = 8, i = 9, j = 10;
    unsigned k = 11, l = 12, m = 13, n = 14, o = 15, p = 16, q = 17, r = 18, s = 19, t = 20;
    int it;
    for (it = 0; it < 37; it++) {
        a += b ^ (unsigned)it; b += c * 3; c ^= d + (unsigned)it; d -= e >> 1; e += f & 0xff;
        f += g * h; g ^= h; h += i - j; i ^= j << 2; j += k;
        k -= l; l ^= m * 7; m += n; n ^= o + 9; o += p >> 3;
        p ^= q; q += r * 5; r -= s; s ^= t << 1; t += a & 0x3f;
    }
    printf("%u %u %u %u %u %u %u %u %u %u\n", a, b, c, d, e, f, g, h, i, j);
    printf("%u %u %u %u %u %u %u %u %u %u\n", k, l, m, n, o, p, q, r, s, t);
    printf("%u\n", ((a + b) * (c - d) ^ (e + f) * (g - h)) + ((i ^ j) * (k + l) - (m ^ n) * (o + p)) + (q * r - s * t));
    return (int)((a ^ t) & 0x7f);
}
