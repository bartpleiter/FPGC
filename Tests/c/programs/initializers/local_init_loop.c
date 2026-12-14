int main(void)
{
    int total = 0;
    for (int k = 0; k < 4; k++) {
        int a[3] = {k, k * 2};
        a[2] += k;
        total += a[0] + a[1] + a[2];
        a[0] = 100;
    }
    return total;
}
