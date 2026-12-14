int putchar(int c);

void mul(int a[3][3], int b[3][3], int c[3][3])
{
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            int s = 0;
            for (int k = 0; k < 3; k++)
                s += a[i][k] * b[k][j];
            c[i][j] = s;
        }
}

void print(int n)
{
    if (n >= 10)
        print(n / 10);
    putchar('0' + n % 10);
}

int main(void)
{
    int a[3][3];
    int b[3][3];
    int c[3][3];
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            a[i][j] = i + j;
            b[i][j] = i * 3 + j + 1;
        }
    mul(a, b, c);
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            print(c[i][j]);
            putchar(j == 2 ? '\n' : ' ');
        }
    return c[2][2] % 256;
}
