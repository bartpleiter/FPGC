int putchar(int c);

void reverse(int *lo, int *hi)
{
    while (lo < hi) {
        int t = *lo;
        *lo++ = *hi;
        *hi-- = t;
    }
}

int main(void)
{
    int s[7];
    for (int i = 0; i < 7; i++)
        s[i] = 'a' + i;
    reverse(s, s + 6);
    for (int *p = s; p < s + 7; p++)
        putchar(*p);
    putchar('\n');
    return s[0];
}
