int length(int *s)
{
    int *p = s;
    while (*p)
        p++;
    return p - s;
}

int main(void)
{
    int s[20];
    int i;
    for (i = 0; i < 13; i++)
        s[i] = i + 1;
    s[i] = 0;
    return length(s) * 10 + length(s + 10);
}
