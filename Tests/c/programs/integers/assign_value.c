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
    char c;
    unsigned char uc;
    short s;
    int x;
    int y;
    x = (c = 300);
    pi(x);
    y = (uc = -1);
    pi(y);
    pi(s = 70000);
    x = y = c = 1000;
    pi(x);
    pi(y);
    pi((uc = 255) + 1);
    return (uc = 513);
}
