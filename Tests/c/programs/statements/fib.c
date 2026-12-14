int main(void)
{
    int a = 0;
    int b = 1;
    int i;
    for (i = 0; i < 20; i++) {
        int t = a + b;
        a = b;
        b = t;
    }
    return a % 256;
}
