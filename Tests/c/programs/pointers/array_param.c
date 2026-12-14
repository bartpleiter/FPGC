int sum(int a[10], int n)
{
    int s = 0;
    for (int i = 0; i < n; i++)
        s += a[i];
    return s;
}

int sum_ptr(int *p, int n)
{
    int s = 0;
    while (n--)
        s += *p++;
    return s;
}

int main(void)
{
    int a[10];
    for (int i = 0; i < 10; i++)
        a[i] = i + 1;
    return sum(a, 10) + sum_ptr(a + 5, 3);
}
