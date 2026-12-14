int putchar(int c);

void print_uint(int n)
{
    if (n >= 10)
        print_uint(n / 10);
    putchar('0' + n % 10);
}

void print_int(int n)
{
    if (n < 0) {
        putchar('-');
        if (n == -2147483647 - 1) {
            putchar('2');
            n = -147483648;
        }
        n = -n;
    }
    print_uint(n);
}

int main(void)
{
    print_int(0); putchar(' ');
    print_int(42); putchar(' ');
    print_int(-17); putchar(' ');
    print_int(2147483647); putchar(' ');
    print_int(-2147483647 - 1); putchar('\n');
    return 0;
}
