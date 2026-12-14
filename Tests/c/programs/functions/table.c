int putchar(int c);

void digit(int d)
{
    putchar('0' + d);
}

void two(int n)
{
    digit(n / 10);
    digit(n % 10);
}

int main(void)
{
    for (int i = 1; i <= 9; i++) {
        for (int j = 1; j <= 9; j++) {
            two(i * j);
            putchar(j == 9 ? '\n' : ' ');
        }
    }
    return 0;
}
