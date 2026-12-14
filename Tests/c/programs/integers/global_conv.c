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

char g1 = 300;
unsigned char g2 = -1;
short g3 = 70000;
unsigned g4 = -1;
char g5[4] = { 255, 256, -129, 127 + 1 };
unsigned short g6[3] = { -1, 65536 + 5, -65535 };
long g7 = 0xFFFFFFFF;
int g8 = (char)200;
unsigned g9 = (unsigned)-1 / 2;
int g10 = 7u - 8;
int g11 = 0x80000000 >> 31;
int g12 = -8 >> 1;
int g13 = (unsigned char)-1 + 1;
int g14 = (short)-1 == -1;
unsigned g15 = -2147483647 - 1;
int a[(unsigned char)260];
unsigned long g16 = 3000000000u;
int g17 = 10 / 3 * 3 + 10 % 3;
int g18 = -7 / 2 + -7 % 2 * 10;
int g19 = (unsigned)-7 / 2 > 0;

int main(void)
{
    int i;
    pi(g1); pu(g2); pi(g3); pu(g4);
    for (i = 0; i < 4; i++) pi(g5[i]);
    for (i = 0; i < 3; i++) pu(g6[i]);
    pi(g7); pi(g8); pu(g9); pi(g10); pi(g11); pi(g12); pi(g13); pi(g14); pu(g15);
    pu(sizeof a); pu(g16); pi(g17); pi(g18); pi(g19);
    return g2;
}
