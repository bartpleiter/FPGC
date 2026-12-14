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

char *names[] = { "zero", "one", "two", "three" };
char *empty[3] = { "x" };

int main(void)
{
    char *local[] = { "alpha", "beta", "gamma" };
    int i;
    for (i = 0; i < 4; i++)
        ps(names[i]);
    for (i = 0; i < 3; i++)
        ps(local[i]);
    pi(empty[1] == 0);
    ps(empty[0]);
    pu(sizeof names / sizeof names[0]);
    return names[3][1];
}
