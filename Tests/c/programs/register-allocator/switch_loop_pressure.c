/* a loop with a switch: many values written in some blocks and read in others */
#include <stdio.h>

int main(void)
{
    unsigned a = 0, b = 1, c = 2, d = 3, e = 4, f = 5, g = 6, h = 7;
    int i;
    unsigned state = 12345;
    for (i = 0; i < 500; i++) {
        state = state * 1103515245u + 12345u;
        switch ((state >> 16) % 6) {
        case 0: a += b; b ^= c; break;
        case 1: c += d * 3; d -= e; break;
        case 2: e ^= f << 1; f += g; break;
        case 3: g -= h; h += a & 15; break;
        case 4: a ^= h; c += e; e -= g; break;
        default: b += d + f + h; break;
        }
        if (a > 100000)
            a -= 99999;
    }
    printf("%u %u %u %u %u %u %u %u %u\n", a, b, c, d, e, f, g, h, state);
    return (int)((a + b + c + d) & 0x7f);
}
