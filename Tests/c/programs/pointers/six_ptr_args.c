void set(int *a, int *b, int *c, int *d, int *e, int *f)
{
    *a = 1; *b = 2; *c = 3; *d = 4; *e = 5; *f = 6;
}

int main(void)
{
    int v[6];
    set(&v[5], &v[4], &v[3], v + 2, v + 1, v);
    return v[0] * 100000 % 251 + v[1] * 10 + v[4] * 3 + v[5];
}
