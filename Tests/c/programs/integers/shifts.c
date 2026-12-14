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
    unsigned u = -16;
    int i = -16;
    char c = -16;
    unsigned char uc = 240;
    unsigned short us = 65535;
    long l = -1;
    unsigned long ul = -1;
    pu(u >> 2);
    pi(i >> 2);
    pi(c >> 2);
    pi(uc >> 2);
    pi(us << 15 >> 20);
    pi(l >> 31);
    pu(ul >> 31);
    pi(uc << 3);
    pu(u << 1 >> 1);
    pi(1 << uc - 230);
    return uc >> 4;
}
