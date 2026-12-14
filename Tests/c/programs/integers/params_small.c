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

char narrow(int x)
{
    return x;
}

unsigned char unarrow(int x)
{
    return x;
}

short half(short a, unsigned short b)
{
    return a + b;
}

int take(char a, unsigned char b, short c, unsigned short d, char e, unsigned char f)
{
    return a * 1000000 + b * 10000 + c * 100 + d + e + f;
}

int main(void)
{
    pi(narrow(300));
    pi(narrow(-129));
    pu(unarrow(-1));
    pi(half(-1, 65535));
    pi(half(30000, 30000));
    pi(take(1000, 1000, 70000, 70001, -1, -1));
    pi(take(-2, 255, -3, 65535, 128, 128));
    return unarrow(511);
}
