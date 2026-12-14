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

void ps(char *s)
{
    while (*s) {
        putchar(*s);
        s++;
    }
    putchar(10);
}

int ga[] = { 1, 2, 3, 4, 5 };
short gs[] = { -1, -2, };
int g2[][2] = { { 1, 2 }, { 3, 4 }, { 5, 6 } };

int sum(int *a, int n)
{
    int s = 0;
    int i;
    for (i = 0; i < n; i++)
        s += a[i];
    return s;
}

int main(void)
{
    int la[] = { 10, 20, 30 };
    char lc[] = { 'o', 'k', 0 };
    unsigned char lu[] = { 255, 1 };
    pu(sizeof ga); pu(sizeof gs); pu(sizeof g2); pu(sizeof la); pu(sizeof lc); pu(sizeof lu);
    pi(sum(ga, sizeof ga / sizeof ga[0]));
    pi(sum(la, 3));
    pi(gs[1]);
    pi(g2[2][1]);
    ps(lc);
    return lu[0] + lu[1];
}
