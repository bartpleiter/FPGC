int putchar(int c);

void sort(int *a, int n)
{
    for (int i = 0; i < n - 1; i++)
        for (int j = 0; j < n - 1 - i; j++)
            if (a[j] > a[j + 1]) {
                int t = a[j];
                a[j] = a[j + 1];
                a[j + 1] = t;
            }
}

void print(int n)
{
    if (n < 0) {
        putchar('-');
        n = -n;
    }
    if (n >= 10)
        print(n / 10);
    putchar('0' + n % 10);
}

int main(void)
{
    int a[12];
    int x = 17;
    for (int i = 0; i < 12; i++) {
        x = (x * 37 + 11) % 101;
        a[i] = x - 50;
    }
    sort(a, 12);
    for (int i = 0; i < 12; i++) {
        print(a[i]);
        putchar(i == 11 ? '\n' : ' ');
    }
    return a[0] < a[11];
}
