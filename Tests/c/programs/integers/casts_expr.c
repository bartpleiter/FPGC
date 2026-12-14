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

int main(void)
{
    int x = 200;
    int y = 3;
    short a = 300;
    short b = 300;
    unsigned u;
    pi((unsigned char)x * 2);
    pi((char)x * 2);
    pi((short)(a * b));
    pi(a * b);
    u = (unsigned)-x / y;
    pu(u);
    pi((int)(unsigned)-x / y);
    pi((char)(unsigned char)(char)x);
    pi(-(unsigned char)x);
    pi((unsigned short)-1 >> 15);
    pi((short)-1 >> 15);
    pi(sizeof((char)1));
    pi(sizeof((short)1 + (char)1));
    pu(sizeof 1u + sizeof 1L);
    return (char)x + 100;
}
