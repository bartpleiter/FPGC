int gcd(int a, int b)
{
    return b == 0 ? a : gcd(b, a % b);
}

int main(void)
{
    return gcd(1071, 462) + gcd(17, 5) * 100;
}
