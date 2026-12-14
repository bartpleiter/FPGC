int main(void)
{
    int r = 0;
    int a = 1;
    int b = 0;
    if (a)
        if (b)
            r = 1;
        else
            r = 2;
    if (b)
        if (a)
            r = r + 10;
        else
            r = r + 20;
    return r;
}
