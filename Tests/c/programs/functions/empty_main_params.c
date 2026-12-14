int f(void)
{
    return 9;
}

int g()
{
    return f() * f();
}

int main()
{
    return g() + f();
}
