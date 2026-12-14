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

short acc(short *a, int n)
{
    short s = 0;
    int i;
    for (i = 0; i < n; i++)
        s += a[i];
    return s;
}

int main(void)
{
    short a[8];
    unsigned short b[8];
    int i;
    for (i = 0; i < 8; i++) {
        a[i] = 9000 * (i + 1);
        b[i] = 9000 * (i + 1);
    }
    pi(acc(a, 8));
    pi(acc(a, 3));
    pi(b[7] + b[6]);
    pi(a[7] + a[6]);
    return acc(a, 2) / 100;
}
