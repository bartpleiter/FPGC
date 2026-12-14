int putchar(int c);

void line(int n)
{
    while (n > 0) {
        putchar('-');
        n--;
    }
    putchar('\n');
}

void maybe(int x)
{
    if (x)
        return;
    putchar('?');
}

int main(void)
{
    line(3);
    line(10);
    maybe(1);
    maybe(0);
    putchar('\n');
    return 7;
}
