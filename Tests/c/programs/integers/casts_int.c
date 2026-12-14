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
    int big = 300;
    int neg = -1;
    pi((char)big);
    pu((unsigned char)neg);
    pi((short)70000);
    pu((unsigned short)-2);
    pu((unsigned)neg);
    pi((int)4294967295u);
    pi((char)(big + 1));
    pi((char)big + 1);
    pi((signed char)200);
    pu((unsigned long)-5);
    pi((long)0xFFFFFFFF);
    (void)big;
    (void)(big + 1);
    return (unsigned char)(neg - 4);
}
