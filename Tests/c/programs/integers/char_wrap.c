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
    char c = 127;
    unsigned char uc = 255;
    signed char sc = -128;
    c++;
    pi(c);
    uc++;
    pu(uc);
    sc--;
    pi(sc);
    c = 300;
    pi(c);
    uc = -1;
    pu(uc);
    uc = 256 + 7;
    pu(uc);
    c = -129;
    pi(c);
    return uc;
}
