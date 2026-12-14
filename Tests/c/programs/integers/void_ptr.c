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

void copy(void *dst, void *src, int n)
{
    char *d = dst;
    char *s = src;
    int i;
    for (i = 0; i < n; i++)
        d[i] = s[i];
}

void *pick(int which, void *a, void *b)
{
    return which ? a : b;
}

int main(void)
{
    int a[4];
    int b[4];
    int i;
    int *p;
    void *v;
    short s = 7;
    for (i = 0; i < 4; i++) {
        a[i] = i * 111;
        b[i] = 0;
    }
    copy(b, a, sizeof a);
    for (i = 0; i < 4; i++)
        pi(b[i]);
    v = &a[2];
    p = v;
    pi(*p);
    pi(v == p);
    pi(v == (void *)0);
    p = pick(1, &a[1], &b[3]);
    pi(*p);
    v = &s;
    pi(*(short *)v);
    v = 0;
    pi(v == 0);
    return b[3] / 3;
}
