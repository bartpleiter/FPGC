int main(void)
{
    int x;
    int *p;
    int a[5];
    int m[3][4];
    int *ps[3];
    int b[sizeof(int) + 1];
    int r = 0;
    r = r + sizeof(int) + sizeof(int *) + sizeof(int **);
    r = r + sizeof x + sizeof p + sizeof *p;
    r = r + sizeof a + sizeof(a) + sizeof a[0];
    r = r + sizeof m + sizeof m[1] + sizeof m[1][2];
    r = r + sizeof ps + sizeof b;
    r = r + sizeof(int[7]) + sizeof(int *[2]) + sizeof(int[2][3]);
    return r;
}
