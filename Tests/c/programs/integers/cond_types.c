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
    unsigned u = 0;
    int i = -1;
    char c = -1;
    unsigned char uc = 255;
    pi((1 ? i : u) > 0);
    pi((0 ? u : i) > 0);
    pi((1 ? c : uc) < 0);
    pi((1 ? c : i) < 0);
    pu(1 ? c : u);
    pi(sizeof(1 ? c : c));
    return (1 ? uc : c) == 255;
}
