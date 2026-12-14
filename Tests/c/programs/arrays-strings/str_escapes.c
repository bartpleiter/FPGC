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
    char *s = "\t\n\\\"\x41\101\'?\a\b\f\v\r";
    int i;
    for (i = 0; s[i]; i++)
        pu(s[i]);
    pu(sizeof "a\0b");
    pu("a\0b"[2]);
    pi("\xff"[0]);
    pi("\377"[0]);
    return sizeof "\x41\x42";
}
