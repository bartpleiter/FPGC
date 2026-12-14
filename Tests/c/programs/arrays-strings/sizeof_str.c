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

int main(void)
{
    char a[] = "hello";
    char *p = "hello";
    pu(sizeof "hello");
    pu(sizeof("a" "bc"));
    pu(sizeof a);
    pu(sizeof p);
    pu(sizeof "");
    return sizeof "12345678901234567890";
}
