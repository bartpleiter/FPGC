int main(void)
{
    int a = -17;
    int b = 4;
    int r = 0;
    r = r * 7 + (a / b + 10);
    r = r * 7 + (a % b + 10);
    r = r * 7 + ((a >> 2) + 10);
    r = r * 7 + (a < b);
    r = r * 7 + (-a > b);
    r = r * 7 + ((a ^ b) & 15);
    a = -a;
    a <<= 3;
    return (r + a) & 255;
}
