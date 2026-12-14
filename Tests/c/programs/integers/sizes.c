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

int main(void)
{
    char c; short s; long l; unsigned char uc; char a[7]; short sa[3]; char *pc; unsigned long ul;
    pu(sizeof(char)); pu(sizeof(signed char)); pu(sizeof(unsigned char));
    pu(sizeof(short)); pu(sizeof(unsigned short int)); pu(sizeof(int)); pu(sizeof(unsigned));
    pu(sizeof(long)); pu(sizeof(unsigned long int)); pu(sizeof c); pu(sizeof s); pu(sizeof l);
    pu(sizeof uc); pu(sizeof a); pu(sizeof sa); pu(sizeof pc); pu(sizeof ul); pu(sizeof(char *));
    pu(sizeof(short[5])); pu(sizeof(c + c)); pu(sizeof(s * 2));
    return sizeof(sa) + sizeof(a);
}
