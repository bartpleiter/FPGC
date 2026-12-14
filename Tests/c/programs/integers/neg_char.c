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
    char c = -128;
    unsigned char uc = 128;
    short s = -32768;
    pi(-c);
    pi(~c);
    pi(!c);
    pi(-uc);
    pi(~uc);
    pi(-s);
    pi(c * c);
    pi(c / 2);
    pi(c % 3);
    pi(uc % 3);
    return -c - 100;
}
