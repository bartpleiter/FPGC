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

int bump(void)
{
    char s[] = "aaa";
    s[1]++;
    ps(s);
    return s[1];
}

int main(void)
{
    char buf[] = "hello";
    int r;
    buf[0] = 'j';
    ps(buf);
    r = bump();
    r = r + bump();
    return r - 190;
}
