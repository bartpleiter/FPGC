int main(void)
{
    int a[5];
    int *end = a + 5;
    int *p;
    int *n = 0;
    int r = 0;
    for (p = a; p < end; p++)
        *p = 3;
    for (p = a; p != end; ++p)
        r += *p;
    if (!n)
        r += 100;
    if (n == 0)
        r += 1;
    if (p == end && p > a && a <= p && end >= a)
        r += 10;
    if (p)
        r += 1000;
    return r % 256;
}
