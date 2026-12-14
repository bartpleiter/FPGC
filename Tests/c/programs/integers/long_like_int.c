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

long sum(long a, unsigned long b)
{
    return a + b;
}

int main(void)
{
    long a = -5;
    unsigned long b = 3;
    int i = -2;
    unsigned u = 7;
    pi(a * 3);
    pu(sum(a, b));
    pi(sum(a, b) > 0);
    pi(a + i);
    pu(a + u);
    pi(a / i);
    pu(b - u);
    pi(a < b);
    pi(i < b);
    pi(a < i);
    return a + 10;
}
