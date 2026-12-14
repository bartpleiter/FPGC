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
    int x = 0x11223344;
    short s = -2;
    unsigned char *p = (unsigned char *)&x;
    char *q = (char *)&x;
    int i;
    for (i = 0; i < 4; i++)
        pu(p[i]);
    p = (unsigned char *)&s;
    pu(p[0]);
    pu(p[1]);
    q[0] = -1;
    pu(x);
    q[1] = 0;
    q[0] = 0;
    pu(x);
    return p[1];
}
