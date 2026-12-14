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
    char c = 100;
    unsigned char uc = 250;
    short s = 30000;
    unsigned short us = 65535;
    c += 100;
    pi(c);
    c *= 3;
    pi(c);
    c -= 200;
    pi(c);
    c = 100;
    c <<= 2;
    pi(c);
    c >>= 1;
    pi(c);
    uc += 10;
    pu(uc);
    uc -= 20;
    pu(uc);
    uc *= uc;
    pu(uc);
    uc /= 3;
    pu(uc);
    s += s;
    pi(s);
    s %= 1000;
    pi(s);
    us += 2;
    pu(us);
    us |= 65280;
    pu(us);
    us ^= -1;
    pu(us);
    us &= 300;
    pu(us);
    return c + 64;
}
