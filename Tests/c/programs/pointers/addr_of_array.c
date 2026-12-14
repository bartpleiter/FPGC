int main(void)
{
    int a[6];
    int i;
    for (i = 0; i < 6; i++)
        a[i] = i * 7;
    return sizeof *&a + (*&a)[3] + *(&a)[0];
}
