int main(void)
{
    int s = 0;
    int i;
    for (i = 0; i < 10; i++)
        s += i * i;
    for (int j = 3; j; j--)
        s = s * 2;
    return s % 256;
}
