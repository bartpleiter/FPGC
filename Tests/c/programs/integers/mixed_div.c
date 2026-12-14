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
    int a = -7;
    unsigned b = 2;
    long c = -9;
    unsigned short d = 4;
    char e = -9;
    pu(a / b);
    pu(a % b);
    pi(c / d);
    pi(c % d);
    pi(e / d);
    pi(e % 4);
    pu(e / b);
    pi(a / e);
    return d / b;
}
