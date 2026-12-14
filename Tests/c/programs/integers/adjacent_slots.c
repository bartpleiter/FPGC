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
    char c1;
    short s1;
    char c2;
    int i1;
    char c3;
    char c4;
    unsigned short s2;
    char c5;
    char a[3];
    char c6;
    c1 = 1; s1 = 2; c2 = 3; i1 = 4; c3 = 5; c4 = 6; s2 = 7; c5 = 8;
    a[0] = 9; a[1] = 10; a[2] = 11; c6 = 12;
    s1 = -1;
    i1 = -1;
    s2 = -1;
    a[1] = -1;
    pi(c1); pi(s1); pi(c2); pi(i1); pi(c3); pi(c4); pu(s2); pi(c5);
    pi(a[0]); pi(a[1]); pi(a[2]); pi(c6);
    return c1 + c2 + c3 + c4 + c5 + c6 + a[0] + a[2];
}
