int main(void)
{
    int a = 7;
    int r = 0;
    if (a > 5)
        r = r + 1;
    if (a < 5)
        r = r + 100;
    else
        r = r + 2;
    if (a == 7) {
        r = r + 4;
        if (a != 7)
            r = r + 100;
        else if (a - 7)
            r = r + 100;
        else
            r = r + 8;
    }
    if (0)
        ;
    else
        r = r + 16;
    return r;
}
