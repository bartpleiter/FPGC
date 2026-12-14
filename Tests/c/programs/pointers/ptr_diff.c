int main(void)
{
    int a[10];
    int m[3][4];
    int *p = &a[7];
    int *q = &a[2];
    int r = p - q;
    r = r * 10 + (q - p + 9);
    r = r * 10 + (&m[2][0] - &m[0][0]);
    return r;
}
