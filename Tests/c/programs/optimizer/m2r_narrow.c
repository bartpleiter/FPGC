/* narrow locals (mem2reg's 1- and 2-byte variables, extended on every load): char, signed and
 * unsigned char, short, unsigned short and _Bool, wrapping when stored, in loops and phis */
#include <stdio.h>

static unsigned narrow(int n)
{
    signed char sc = 100;
    unsigned char uc = 200;
    short ss = 30000;
    unsigned short us = 65000;
    char c = 'a';
    _Bool b = 0;
    int i;
    unsigned acc = 0;
    for (i = 0; i < n; i++) {
        sc = (signed char)(sc + 17);
        uc = (unsigned char)(uc + 29);
        ss = (short)(ss + 1234);
        us = (unsigned short)(us + 4321);
        c = (char)(c + 1);
        b = (_Bool)(i & 2);
        acc = acc * 7u + (unsigned)(sc + uc + ss + us + c + b);
        if (sc < 0)
            acc ^= 0x55;
        if (us > 60000)
            acc += 3;
    }
    return acc;
}

static unsigned char sum_bytes(unsigned n)
{
    unsigned char s = 0;
    while (n) {
        s = (unsigned char)(s + (n & 0xff));
        n >>= 3;
    }
    return s;
}

static short pick(int k)
{
    short r;
    if (k > 2)
        r = (short)(k * 20000);
    else
        r = (short)-k;
    return r;
}

int main(void)
{
    int i;
    for (i = 0; i < 8; i++)
        printf("%u %u %d\n", narrow(i * 5), (unsigned)sum_bytes(0x12345678u * (unsigned)(i + 1)), pick(i));
    return 0;
}
