int putchar(int c);

int is_prime(int n)
{
    if (n < 2)
        return 0;
    for (int d = 2; d * d <= n; d++)
        if (n % d == 0)
            return 0;
    return 1;
}

void print(int n)
{
    if (n >= 10)
        print(n / 10);
    putchar('0' + n % 10);
}

int main(void)
{
    int count = 0;
    for (int n = 0; n < 200; n++) {
        if (is_prime(n)) {
            print(n);
            putchar(' ');
            count++;
        }
    }
    putchar('\n');
    return count;
}
