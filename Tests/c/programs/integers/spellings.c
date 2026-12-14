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

signed int a1 = -1;
int signed a2 = -2;
unsigned int a3 = 3;
int unsigned a4 = 4;
long int a5 = -5;
int long a6 = -6;
signed long int a7 = -7;
long signed int a8 = -8;
unsigned long int a9 = 9;
long unsigned a10 = 10;
short int a11 = -11;
int short a12 = -12;
signed short a13 = -13;
unsigned short int a14 = 14;
short unsigned a15 = 15;
signed char a16 = -16;
char signed a17 = -17;
char unsigned a18 = 200;
signed a19 = -19;
unsigned a20 = 20;

int main(void)
{
    pi(a1 + a2 + a3 + a4 + a5 + a6 + a7 + a8 + a9 + a10);
    pi(a11 + a12 + a13 + a14 + a15 + a16 + a17 + a18 + a19 + a20);
    pi(sizeof a11 + sizeof a16 + sizeof a10 + sizeof a20);
    return a18;
}
