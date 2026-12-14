int x = 7;

int get(void)
{
    return x;
}

int main(void)
{
    int r = x;
    int x = 3;
    r = r * 10 + x;
    {
        x = 5;
    }
    r = r * 10 + get();
    return r % 256 + x;
}
