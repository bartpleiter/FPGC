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

void sort(char *a, int n)
{
    int i;
    int j;
    for (i = 0; i < n; i++)
        for (j = 0; j + 1 < n - i; j++)
            if (a[j] > a[j + 1]) {
                char t = a[j];
                a[j] = a[j + 1];
                a[j + 1] = t;
            }
}

int main(void)
{
    char a[9];
    int i;
    a[0] = 100; a[1] = -100; a[2] = 0; a[3] = 127; a[4] = -128;
    a[5] = 5; a[6] = -5; a[7] = 200; a[8] = 1;
    sort(a, 9);
    for (i = 0; i < 9; i++)
        pi(a[i]);
    return a[8];
}
