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

int utoa(unsigned v, char *buf)
{
    char tmp[12];
    int n = 0;
    int i;
    do {
        tmp[n] = '0' + v % 10;
        n++;
        v /= 10;
    } while (v);
    for (i = 0; i < n; i++)
        buf[i] = tmp[n - 1 - i];
    buf[n] = 0;
    return n;
}

int main(void)
{
    char buf[12];
    char *p;
    unsigned big = -1;
    int n;
    n = utoa(big, buf);
    for (p = buf; *p; p++)
        putchar(*p);
    putchar(10);
    n = n + utoa(4096, buf);
    for (p = buf; *p; p++)
        putchar(*p);
    putchar(10);
    return n;
}
