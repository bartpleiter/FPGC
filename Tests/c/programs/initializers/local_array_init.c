int main(void)
{
    int x = 4;
    int a[5] = {1, 2, x + 1};
    int m[2][3] = {{1}, {x, x * 2}};
    int z[50] = {9};
    int s = 0;
    for (int i = 0; i < 5; i++)
        s = s * 3 + a[i];
    for (int i = 0; i < 50; i++)
        s += z[i];
    return (s + m[0][0] + m[0][1] + m[1][0] + m[1][1] + m[1][2]) % 256;
}
