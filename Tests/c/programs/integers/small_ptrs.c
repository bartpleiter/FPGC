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
    char a[8];
    short s[8];
    char *q;
    short *r;
    short *e;
    int i;
    for (i = 0; i < 8; i++) {
        a[i] = 'a' + i;
        s[i] = -i * 1000;
    }
    q = a;
    q = q + 3;
    pi(*q);
    q++;
    pi(*q);
    pi(q - a);
    pi(q[-2]);
    r = s;
    r += 5;
    pi(*r);
    e = &s[7];
    pi(e - r);
    pi(*--e);
    q = &a[1];
    pi(q == &a[1]);
    pi(&s[3] - &s[1]);
    return q - a;
}
