int main(void)
{
    int i = 0;
    int j;
    int n = 0;
    for (; i < 5;)
        i += 2;
    for (i = 0, j = 10; i < j; i++, j--)
        n++;
    for (;;) {
        n += 10;
        if (n > 40)
            break;
    }
    return n + i;
}
