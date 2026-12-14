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
    unsigned char i;
    char j;
    unsigned short k;
    int n = 0;
    for (i = 250; i != 4; i++)
        n++;
    pi(n);
    n = 0;
    for (j = 120; j > 0; j++)
        n++;
    pi(n);
    pi(j);
    n = 0;
    for (k = 65530; k != 3; k++)
        n++;
    pi(n);
    return n;
}
