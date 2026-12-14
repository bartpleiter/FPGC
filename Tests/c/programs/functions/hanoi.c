int putchar(int c);

void move(int n, int from, int to, int via)
{
    if (n == 0)
        return;
    move(n - 1, from, via, to);
    if (n >= 3) {
        putchar('0' + n);
        putchar('A' + from);
        putchar('A' + to);
        putchar('\n');
    }
    move(n - 1, via, to, from);
}

int main(void)
{
    move(5, 0, 2, 1);
    return 0;
}
