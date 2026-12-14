int main(void)
{
    int a = 5;
    int b;
    b = (a += 3) * 2;
    b = b + (a -= 1);
    b = b - (a *= 2);
    return a * 10 + b;
}
