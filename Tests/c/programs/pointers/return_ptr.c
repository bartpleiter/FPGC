int *larger(int *a, int *b)
{
    return *a > *b ? a : b;
}

int main(void)
{
    int x = 4;
    int y = 11;
    *larger(&x, &y) = 1;
    *larger(&x, &y) += 20;
    return x * 10 + y;
}
