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
    _Bool flags[10];
    int i;
    int n = 0;
    _Bool any = 0;
    _Bool all = 1;
    for (i = 0; i < 10; i++)
        flags[i] = i % 3;
    for (i = 0; i < 10; i++) {
        n += flags[i];
        any = any || flags[i];
        all = all && flags[i];
    }
    pi(n);
    pi(any);
    pi(all);
    pi(flags[1] == 1);
    pi(flags[2] == 1);
    pi((_Bool)(i - 10) == 0);
    if (flags[5])
        n = n + 100;
    return n;
}
