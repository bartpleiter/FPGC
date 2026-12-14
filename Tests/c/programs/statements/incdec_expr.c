int main(void)
{
    int i = 0;
    int s = 0;
    s = s + i++ * 10;
    s = s + ++i * 10;
    s = s + i--;
    s = s + i--;
    return s * 2 + i;
}
