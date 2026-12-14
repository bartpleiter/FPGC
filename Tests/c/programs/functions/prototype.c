int twice(int x);
int square(int x);

int main()
{
    return twice(square(5)) + square(twice(2));
}

int twice(int x)
{
    return x + x;
}

int square(int x)
{
    return x * x;
}
