int main(void)
{
    int x = 100;
    int n = 0;
    while ((x = x - 7) > 0)
        n++;
    return n * 10 - x;
}
