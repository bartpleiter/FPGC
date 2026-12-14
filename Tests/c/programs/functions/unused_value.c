int bump(int x)
{
    return x + 1;
}

int main(void)
{
    int a = 3;
    bump(a);
    bump(bump(a));
    a = bump(a);
    return a;
}
