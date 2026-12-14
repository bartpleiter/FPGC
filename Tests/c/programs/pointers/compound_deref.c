int main(void)
{
    int a[4];
    int *p = a;
    int i = 0;
    a[0] = 1; a[1] = 2; a[2] = 3; a[3] = 4;
    *p += 5;
    p[1] *= 3;
    p[2] <<= 2;
    a[3] -= a[0];
    a[i++] |= 16;
    a[i] ^= 1;
    return a[0] + a[1] * 2 + a[2] * 3 + a[3] * 4 + i;
}
