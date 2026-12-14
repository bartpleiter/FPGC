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

_Bool tobool(int x)
{
    return x;
}

int main(void)
{
    _Bool b = 5;
    _Bool c = 0;
    _Bool arr[4];
    unsigned char uc;
    pi(b);
    b = -1;
    pi(b);
    b = 256;
    pi(b);
    pi(tobool(256));
    uc = 256;
    pi(uc);
    pi((_Bool)256);
    pi((_Bool)0);
    b++;
    pi(b);
    b--;
    pi(b);
    b--;
    pi(b);
    c += 7;
    pi(c);
    pi(b + c + c);
    pu(sizeof(_Bool));
    pu(sizeof arr);
    arr[0] = 2; arr[1] = 0; arr[2] = -5; arr[3] = arr[2] + 1;
    pi(arr[0] + arr[1] + arr[2] + arr[3]);
    pi(!b);
    pi(~c);
    return b + c * 2;
}
