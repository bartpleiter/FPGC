int putchar(int c);

int seed = 12345;
int hist[10];

int rnd(void)
{
    seed = (seed * 1103 + 12345) % 32768;
    return seed;
}

int main(void)
{
    for (int i = 0; i < 1000; i++)
        hist[rnd() % 10]++;
    for (int b = 0; b < 10; b++) {
        int n = hist[b] / 10;
        putchar('0' + b);
        putchar(' ');
        while (n--)
            putchar('*');
        putchar('\n');
    }
    return hist[0] % 256;
}
