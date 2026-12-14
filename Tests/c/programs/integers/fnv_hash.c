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

unsigned fnv(char *s, int n)
{
    unsigned h = -2128831035;
    int i;
    for (i = 0; i < n; i++) {
        unsigned char b = s[i];
        h = h ^ b;
        h = h * 16777619;
    }
    return h;
}

int main(void)
{
    char t[6];
    t[0] = 'h'; t[1] = 'e'; t[2] = 'l'; t[3] = 'l'; t[4] = 'o'; t[5] = -1;
    pu(fnv(t, 5));
    pu(fnv(t, 6));
    return fnv(t, 6) % 256;
}
