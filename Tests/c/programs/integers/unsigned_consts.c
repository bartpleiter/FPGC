int putchar(int c);

void pu(unsigned v)
{
    char d[10];
    int n = 0;
    do { d[n] = '0' + v % 10; n++; v = v / 10; } while (v != 0);
    while (n > 0) { n--; putchar(d[n]); }
    putchar(' ');
}

void pi(int v)
{
    if (v < 0) { putchar('-'); { unsigned m = -(v + 1); pu(m + 1); }; } else pu(v);
}

unsigned rotl(unsigned x, int k)
{
    return (x << k) | (x >> (32 - k));
}

int main(void)
{
    unsigned h = 0x9E3779B9;
    int i;
    for (i = 0; i < 5; i++) {
        h = rotl(h, 5) ^ 0xDEADBEEF;
        h = h * 0x01000193u;
        pu(h);
    }
    pu(0xFFFFFFFF / 16);
    pu(0xFFFFFFFFu % 1000u);
    pi(0x7FFFFFFF + 0 > 0);
    return h & 0xFF;
}
