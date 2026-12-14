int main(void)
{
    int big[10000];
    int last;
    int i;
    for (i = 0; i < 10000; i++)
        big[i] = i % 97;
    last = 0;
    for (i = 0; i < 10000; i++)
        last = last + big[i];
    return last % 256 + (big + 9999 - big) % 10;
}
