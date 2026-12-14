int main(void)
{
    int a[8];
    int *p = a;
    int *q;
    int i;
    for (i = 0; i < 8; i++)
        *(a + i) = i + 1;
    q = p + 5;
    i = *q;
    q = q - 2;
    i = i * 10 + *q;
    q = 1 + q;
    i = i * 10 + *q;
    return (i + (q - p)) % 256;
}
