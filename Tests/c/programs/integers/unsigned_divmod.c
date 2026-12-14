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
    unsigned a = -7;
    int b = -7;
    unsigned long c = -100;
    pu(a / 2);
    pu(a % 10);
    pi(b / 2);
    pi(b % 10);
    { unsigned two = 2; pu(b / two); }
    pu(c / 3);
    pu(c % 7);
    pu(a / b);
    return a % 256;
}
