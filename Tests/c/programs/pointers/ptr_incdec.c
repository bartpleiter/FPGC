int main(void)
{
    int a[6];
    int *p = a;
    int r = 0;
    for (int i = 0; i < 6; i++)
        a[i] = 10 * i;
    r = *p++;
    r = r + *p;
    r = r + *++p;
    (*p)++;
    r = r + *p;
    p += 2;
    r = r + *p;
    p -= 1;
    r = r + *p--;
    r = r + *p;
    ++*p;
    return r + a[2] + a[3];
}
