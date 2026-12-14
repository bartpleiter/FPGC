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

int count(char *s, int c)
{
    int n = 0;
    for (; *s; s++)
        if (*s == c)
            n++;
    return n;
}

int main(void)
{
    char *p = "abcdef";
    char *q;
    p += 3;
    pi(*p);
    pi(p[-1]);
    q = p + 2;
    pi(q - p);
    pi(count("mississippi", 's'));
    pi(count("mississippi", 'p'));
    pi(count("", 'x'));
    return count("aaaa", 'a');
}
