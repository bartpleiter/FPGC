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

int a[(char)258];
int b[3u * 2];
int c[0x10 >> 2];
char d[(unsigned short)65537 + 1];

int main(void)
{
    int e[(unsigned char)-250];
    pu(sizeof a);
    pu(sizeof b);
    pu(sizeof c);
    pu(sizeof d);
    pu(sizeof e);
    return sizeof a + sizeof e;
}
