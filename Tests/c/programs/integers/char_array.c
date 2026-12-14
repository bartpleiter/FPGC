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
    char a[10];
    unsigned char b[10];
    short s[6];
    unsigned short t[6];
    int i;
    int sum = 0;
    for (i = 0; i < 10; i++) {
        a[i] = i * 30;
        b[i] = i * 30;
    }
    for (i = 0; i < 10; i++)
        sum = sum * 3 + a[i] + b[i];
    pi(sum);
    for (i = 0; i < 6; i++) {
        s[i] = i * 10000;
        t[i] = i * 20000;
    }
    for (i = 0; i < 6; i++) {
        pi(s[i]);
        pu(t[i]);
    }
    return a[9] + 128;
}
