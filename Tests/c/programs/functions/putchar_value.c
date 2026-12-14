int putchar(int c);

int main(void)
{
    int r = putchar('A');
    r = r + putchar('\n');
    return r;
}
