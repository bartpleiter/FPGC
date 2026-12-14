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

int f(int a, int b, int c, int d, char e, unsigned char g, short h, unsigned short k)
{
    return e + g + h + k;
}

char g8(char a, char b, char c, char d, char e, char f, char g, char h)
{
    return a + b + c + d + e + f + g + h;
}

int main(void)
{
    pi(f(0, 0, 0, 0, 255, 255, 65535, 65535));
    pi(f(1, 2, 3, 4, 128, 128, 32768, 32768));
    pi(g8(100, 100, 100, 100, 100, 100, 100, 100));
    pi(g8(-1, -1, -1, -1, -1, -1, -1, 255));
    return g8(1, 2, 3, 4, 5, 6, 7, 8);
}
