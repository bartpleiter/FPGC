int main(void)
{
    int x = 1;
    int r = 0;
    {
        int x = 2;
        r = r + x;
        {
            int x = 3;
            r = r * 10 + x;
        }
        r = r * 10 + x;
    }
    r = r * 10 + x;
    for (int x = 7; x < 8; x++)
        r = r + x;
    for (int i = 0; i < 2; i++) {
        int x = i + 5;
        r = r + x;
    }
    return r % 256 + x;
}
