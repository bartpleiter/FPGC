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
    int arr[4];
    char *c;
    unsigned long addr;
    int *back;
    int i;
    for (i = 0; i < 4; i++)
        arr[i] = 0;
    c = (char *)arr;
    c[5] = 1;
    c[6] = 2;
    c[0] = -1;
    for (i = 0; i < 4; i++)
        pu(arr[i]);
    addr = (unsigned long)&arr[2];
    back = (int *)addr;
    *back = 77;
    pi(arr[2]);
    back = (int *)(addr + 4);
    pi(back == &arr[3]);
    pi((int *)(char *)&arr[1] == arr + 1);
    return arr[2];
}
