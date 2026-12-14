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

void hex(unsigned v)
{
    int i;
    for (i = 28; i >= 0; i -= 4)
        putchar("0123456789abcdef"[(v >> i) & 15]);
    putchar(10);
}

int main(void)
{
    hex(0xDEADBEEF);
    hex(305419896);
    pi(*("abc" + 1));
    pi("xyz"[2]);
    pi(2["xyz"]);
    return "AB"[1];
}
