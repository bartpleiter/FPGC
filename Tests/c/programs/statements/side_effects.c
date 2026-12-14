int main(void)
{
    int a = 0;
    int b = 0;
    int c = 0;
    int r;
    r = (a = 1) && (b = 2);
    r = r + ((c = 0) && (b = 9));
    r = r + ((c = 3) || (b = 9));
    r = r + (a ? (a = 4) : (b = 5));
    r = r + (c, a + 1, b);
    return r * 100 % 7 + a * 1000 % 9 + b * 10 + c;
}
