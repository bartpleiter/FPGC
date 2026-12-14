int g = 40;
int *gp = 0;
int *gp2;
int arr[4];

int main(void)
{
    int r = 0;
    if (gp == 0 && !gp2)
        r = 1;
    gp = &g;
    *gp += 2;
    gp2 = arr + 1;
    *gp2 = 5;
    gp2[1] = 6;
    return r + g + arr[1] * arr[2];
}
