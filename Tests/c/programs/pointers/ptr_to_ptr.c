int main(void)
{
    int a = 1;
    int b = 2;
    int *p = &a;
    int **pp = &p;
    **pp = 10;
    *pp = &b;
    **pp = 20;
    *p = *p + 1;
    return a + b;
}
