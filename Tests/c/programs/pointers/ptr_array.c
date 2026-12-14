int main(void)
{
    int x = 1;
    int y = 2;
    int z = 3;
    int *ps[3];
    int **pp;
    ps[0] = &x;
    ps[1] = &y;
    ps[2] = &z;
    for (int i = 0; i < 3; i++)
        *ps[i] *= 10;
    pp = ps + 1;
    **pp += 5;
    return x + y + z + *pp[1];
}
