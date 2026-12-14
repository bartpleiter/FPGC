int main(void)
{
    int a, b, c;
    a = b = c = 7;
    a = a + (b = 2) * c;
    return a + b + c;
}
