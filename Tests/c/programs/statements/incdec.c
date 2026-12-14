int main(void)
{
    int i = 5;
    int a = i++;
    int b = ++i;
    int c = i--;
    int d = --i;
    return a * 1000 % 7 + b * 100 + c * 10 + d + i;
}
