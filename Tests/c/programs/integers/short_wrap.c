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
    short s = 32767;
    unsigned short us = 65535;
    s++;
    pi(s);
    us++;
    pu(us);
    s = 70000;
    pi(s);
    us = -2;
    pu(us);
    s = -32769;
    pi(s);
    us = 65536 * 3 + 9;
    pu(us);
    return us;
}
