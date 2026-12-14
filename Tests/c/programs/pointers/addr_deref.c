int main(void)
{
    int x = 5;
    int *p = &x;
    *p = 7;
    *p = *p * 3 + x;
    return x;
}
