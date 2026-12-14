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

char ga[] = "abc";
char gb[10] = "hi";
char gc[3] = "xyz";
char gm[3][4] = { "abc", "de" };

int main(void)
{
    char a[] = "local";
    char b[8] = "ab";
    char c[2] = "pq";
    char m[2][5] = { "four", "f" };
    int i;
    pu(sizeof ga); pu(sizeof gb); pu(sizeof gc); pu(sizeof a); pu(sizeof b);
    ps(ga);
    ps(gb);
    for (i = 0; i < 10; i++) pu(gb[i]);
    for (i = 0; i < 3; i++) putchar(gc[i]);
    putchar(10);
    for (i = 0; i < 3; i++) ps(gm[i]);
    pu(gm[2][0]);
    ps(a);
    for (i = 0; i < 8; i++) pu(b[i]);
    putchar(c[0]); putchar(c[1]); putchar(10);
    ps(m[0]); ps(m[1]); pu(m[1][4]);
    return sizeof m;
}
