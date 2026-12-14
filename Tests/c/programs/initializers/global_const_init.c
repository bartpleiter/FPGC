int a = 3 * 4 + (1 << 4);
int b = -7;
int c = 'A';
int d = 3 > 2 ? 10 : 20;
int e = (5 && 0) || !0;
int f = ~0x0f & 0xff;
int g = 100 / 7 % 5 - -3;
int arr[2 + 3];

int main(void)
{
    return a + b + c + d + e + f + g + sizeof arr;
}
