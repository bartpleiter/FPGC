int six(int a, int b, int c, int d, int e, int f)
{
    return (a - b) * 100 + (c - d) * 10 + (e - f);
}

int id(int x)
{
    return x;
}

int main(void)
{
    int r = six(id(9), 4, six(1, 1, 1, 1, 7, 2), 3, id(six(0, 0, 0, 0, 8, 1)), six(0, 0, 0, 0, 3, 0));
    return r % 256;
}
