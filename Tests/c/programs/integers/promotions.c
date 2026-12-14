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
    char a = 100;
    char b = 100;
    unsigned char x = 200;
    short s = 30000;
    unsigned short us = 60000;
    int r;
    r = a + b;
    pi(r);
    pi(x + x);
    pi(s + s);
    pi(us + us);
    pi(a * b);
    pi(-x);
    pi(~x);
    pi(x << 4);
    pi(us - 60001);
    return (a + b) / 2;
}
