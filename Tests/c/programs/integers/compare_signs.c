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
    int i = -1;
    unsigned u = 1;
    long l = -1;
    unsigned long ul = 1;
    short s = -1;
    unsigned short us = 1;
    char c = -1;
    unsigned char uc = 1;
    pi(i < u);
    pi(l < ul);
    pi(l < u);
    pi(i < ul);
    pi(s < us);
    pi(c < uc);
    pi(i == -1);
    pi(u > i);
    pi(c == 255);
    pi(uc == 1);
    pi(i <= u);
    pi(s >= us);
    return (i < u) + 2 * (s < us);
}
