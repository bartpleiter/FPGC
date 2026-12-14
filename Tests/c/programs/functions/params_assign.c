int count_down(int n, int step)
{
    int k = 0;
    while (n > 0) {
        n -= step;
        step++;
        k++;
    }
    return k * 16 + step;
}

int main(void)
{
    return count_down(100, 3);
}
