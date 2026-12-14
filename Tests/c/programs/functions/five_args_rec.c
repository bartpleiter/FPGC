int walk(int n, int a, int b, int c, int d)
{
    if (n == 0)
        return a * 1000 + b * 100 + c * 10 + d;
    return walk(n - 1, b, c, d, a);
}

int main(void)
{
    return walk(7, 1, 2, 3, 4) % 256;
}
