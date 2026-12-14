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

char gc = -5;
unsigned char guc = 200;
short gs = -30000;
unsigned short gus = 60000;
long gl = -7;
unsigned long gul = 2000000000;
char gca[5] = { 1, -2, 3, -4, 5 };
unsigned char gua[6] = { 250, 251, 252 };
short gsa[4] = { -1, 2, -3 };
unsigned short gusa[3] = { 65535, 1 };
char gz[3];
short gzs;

int main(void)
{
    int i;
    unsigned sum = 0;
    pi(gc); pu(guc); pi(gs); pu(gus); pi(gl); pu(gul);
    for (i = 0; i < 5; i++) sum = sum * 7 + gca[i];
    for (i = 0; i < 6; i++) sum = sum * 7 + gua[i];
    for (i = 0; i < 4; i++) sum = sum * 7 + gsa[i];
    for (i = 0; i < 3; i++) sum = sum * 7 + gusa[i];
    pu(sum);
    gz[1] = 300;
    gzs = 40000;
    pi(gz[0]); pi(gz[1]); pi(gz[2]); pi(gzs);
    gua[5] = gua[0] + gua[1];
    pu(gua[5]);
    return guc;
}
