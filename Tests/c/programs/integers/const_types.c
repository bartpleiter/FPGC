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
    pu(sizeof(2147483647));
    pu(sizeof 0x80000000);
    pi(0x80000000 > 0);
    pi(0xFFFFFFFF == -1);
    pu(4294967295u);
    pu(10u - 20);
    pi(-1 < 0u);
    pi(-1 < 0);
    pu(037777777777);
    pi(017777777777);
    pu(0xDEADBEEF);
    pu(0xDEADBEEF >> 28);
    pi(1L + 2l);
    pu(2UL * 3ul + 4lu + 5Lu + 6uL);
    pi((0x80000000 >> 31) + (2147483647 >> 30));
    pu(~0u);
    pu(-1u);
    pi(0x80000000 == -2147483647 - 1);
    return 0xFFu;
}
